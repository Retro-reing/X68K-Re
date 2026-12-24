// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#include "AndroidSound.h"
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#define LOG_TAG "X68KCleanDiag"

namespace {

inline uint64_t NowMs()
{
	using namespace std::chrono;
	return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

inline float Hermite4(float y0, float y1, float y2, float y3, float t)
{
	// Catmull-Rom / 4-point Hermite cubic interpolation (C1 continuous)
	float c0 = y1;
	float c1 = 0.5f * (y2 - y0);
	float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
	float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
	return ((c3 * t + c2) * t + c1) * t + c0;
}

} // namespace

AndroidSound::AndroidSound()
	: stream(nullptr), sampleRate(48000), actualSampleRate(48000)
{
	ringBuffer.assign(static_cast<size_t>(kRingCapacityFrames) * 2, 0);
}

AndroidSound::~AndroidSound()
{
	Cleanup();
}

bool AndroidSound::Init(uint32_t rate)
{
	sampleRate = rate;
	actualSampleRate = static_cast<int32_t>(rate);
	writeIdx.store(0, std::memory_order_relaxed);
	readIdx.store(0, std::memory_order_relaxed);
	flushRequested.store(false, std::memory_order_relaxed);
	underrunCount.store(0, std::memory_order_relaxed);
	overrunCount.store(0, std::memory_order_relaxed);
	peakLevel.store(0.0f, std::memory_order_relaxed);
	initialized.store(true, std::memory_order_release);
	return OpenStream();
}

void AndroidSound::Cleanup()
{
	initialized.store(false, std::memory_order_release);
	streamActive.store(false, std::memory_order_release);
	CloseStream();
	writeIdx.store(0, std::memory_order_relaxed);
	readIdx.store(0, std::memory_order_relaxed);
}

void AndroidSound::ClearBuffer()
{
	// Safe lock-free flush: DataCallback consumes this flag with a smooth fade-out.
	flushRequested.store(true, std::memory_order_release);
}

void AndroidSound::Mute(bool mute)
{
	muted.store(mute, std::memory_order_release);
}

void AndroidSound::SetDspConfig(bool enableWarmLpf, bool enableMono)
{
	warmLpfEnabled.store(enableWarmLpf, std::memory_order_relaxed);
	monoEnabled.store(enableMono, std::memory_order_relaxed);
}

void AndroidSound::UpdateFilterCoeffs(int32_t fs)
{
	const float rate = (fs > 8000) ? static_cast<float>(fs) : 48000.0f;
	constexpr float kPi = 3.14159265358979323846f;

	auto makeLpf = [&](float cutoffHz, float q, float& b0, float& b1, float& b2, float& a1, float& a2) {
		const float fc = std::min(cutoffHz, rate * 0.42f);
		const float w0 = 2.0f * kPi * fc / rate;
		const float cosw = std::cos(w0);
		const float sinw = std::sin(w0);
		const float alpha = sinw / (2.0f * q);
		const float invA0 = 1.0f / (1.0f + alpha);
		b1 = (1.0f - cosw) * invA0;
		b0 = 0.5f * b1;
		b2 = b0;
		a1 = (-2.0f * cosw) * invA0;
		a2 = (1.0f - alpha) * invA0;
	};

	// 1. Warm Analog LPF:
	//    - Parallel low-mid warmth shelf up to 360 Hz (+4.8 dB body, clearly audible on handheld speakers & headphones)
	//    - Cascaded 4-pole (24 dB/oct) warm analog LPF at 3.6 kHz (Q1=0.71, Q2=0.95 for warm analog YM3012/CRT character)
	shelfAlpha = 1.0f - std::exp(-2.0f * kPi * 360.0f / rate);
	makeLpf(3600.0f, 0.71f, lpf1B0, lpf1B1, lpf1B2, lpf1A1, lpf1A2);
	makeLpf(3600.0f, 0.95f, lpf2B0, lpf2B1, lpf2B2, lpf2A1, lpf2A2);

	// 2. Real X68000 Internal 7cm Chassis Mono Speaker Voicing:
	//    - 280 Hz cabinet high-pass + 950 Hz (Q=1.1) chassis mid-presence resonance + 2.9 kHz paper-cone LPF
	monoHpfAlpha = 1.0f - std::exp(-2.0f * kPi * 280.0f / rate);
	{
		const float w0 = 2.0f * kPi * std::min(950.0f, rate * 0.40f) / rate;
		const float cosw = std::cos(w0);
		const float sinw = std::sin(w0);
		const float alpha = sinw / (2.0f * 1.10f);
		const float invA0 = 1.0f / (1.0f + alpha);
		monoBpB0 = alpha * invA0;
		monoBpB1 = 0.0f;
		monoBpB2 = -alpha * invA0;
		monoBpA1 = (-2.0f * cosw) * invA0;
		monoBpA2 = (1.0f - alpha) * invA0;
	}
	makeLpf(2900.0f, 0.78f, monoConeB0, monoConeB1, monoConeB2, monoConeA1, monoConeA2);
}

bool AndroidSound::IsActivelyDraining() const
{
	return initialized.load(std::memory_order_acquire) &&
	       streamActive.load(std::memory_order_acquire) &&
	       !muted.load(std::memory_order_acquire);
}

void AndroidSound::PushSamples(const int16_t* interleavedStereo, int numFrames)
{
	if (!interleavedStereo || numFrames <= 0)
		return;
	if (!initialized.load(std::memory_order_acquire) || muted.load(std::memory_order_acquire))
		return;

	const uint32_t w = writeIdx.load(std::memory_order_relaxed);
	const uint32_t r = readIdx.load(std::memory_order_acquire);
	const uint32_t buffered = w - r;
	const uint32_t freeFrames = (buffered < (kRingCapacityFrames - 1))
		? ((kRingCapacityFrames - 1) - buffered)
		: 0u;

	if (freeFrames == 0u)
	{
		overrunCount.fetch_add(1, std::memory_order_relaxed);
		return;
	}

	uint32_t toWrite = static_cast<uint32_t>(numFrames);
	if (toWrite > freeFrames)
	{
		// Keep newest samples cleanly bounded without racing consumer readIdx.
		toWrite = freeFrames;
		overrunCount.fetch_add(1, std::memory_order_relaxed);
	}

	const uint32_t pos = w & kRingMask;
	const uint32_t firstPart = std::min(toWrite, kRingCapacityFrames - pos);
	std::memcpy(&ringBuffer[static_cast<size_t>(pos) * 2],
	            interleavedStereo,
	            static_cast<size_t>(firstPart) * 2 * sizeof(int16_t));

	const uint32_t secondPart = toWrite - firstPart;
	if (secondPart > 0)
	{
		std::memcpy(&ringBuffer[0],
		            interleavedStereo + static_cast<size_t>(firstPart) * 2,
		            static_cast<size_t>(secondPart) * 2 * sizeof(int16_t));
	}

	writeIdx.store(w + toWrite, std::memory_order_release);
}

int AndroidSound::GetBufferedFrames() const
{
	const uint32_t w = writeIdx.load(std::memory_order_acquire);
	const uint32_t r = readIdx.load(std::memory_order_acquire);
	return static_cast<int>(w - r);
}

void AndroidSound::MaybeLogDiagnostics(int speedX100)
{
	const uint64_t now = NowMs();
	if (now - lastDiagLogMs < 5000)
		return;
	lastDiagLogMs = now;

	const int buf = GetBufferedFrames();
	const int tgt = targetFrames.load(std::memory_order_relaxed);
	const float drc = diagDrcRatio.load(std::memory_order_relaxed);
	const uint32_t und = underrunCount.exchange(0, std::memory_order_relaxed);
	const uint32_t ovr = overrunCount.exchange(0, std::memory_order_relaxed);
	const float pk = peakLevel.exchange(0.0f, std::memory_order_relaxed);
	__android_log_print(ANDROID_LOG_ERROR, LOG_TAG,
		"AudioDiag: buf=%d/%d drc=%.5f underruns=%u overruns=%u peak=%.2f speed=%d%% active=%d",
		buf, tgt, drc, und, ovr, pk, speedX100, IsActivelyDraining() ? 1 : 0);
}

void AndroidSound::StartStream()
{
	std::lock_guard<std::mutex> lock(streamMutex);
	if (!initialized.load(std::memory_order_acquire))
		return;
	if (!stream || needRestart.exchange(false, std::memory_order_acq_rel))
	{
		CloseStream();
		OpenStream();
		return;
	}
	if (AAudioStream_requestStart(stream) == AAUDIO_OK)
		streamActive.store(true, std::memory_order_release);
}

void AndroidSound::StopStream()
{
	std::lock_guard<std::mutex> lock(streamMutex);
	streamActive.store(false, std::memory_order_release);
	if (stream)
		AAudioStream_requestPause(stream);
}

void AndroidSound::EnsureActive()
{
	std::lock_guard<std::mutex> lock(streamMutex);
	if (!initialized.load(std::memory_order_acquire))
		return;
	if (muted.load(std::memory_order_acquire))
		return;

	if (!stream || needRestart.exchange(false, std::memory_order_acq_rel))
	{
		CloseStream();
		OpenStream();
		return;
	}

	aaudio_stream_state_t state = AAudioStream_getState(stream);
	if (state == AAUDIO_STREAM_STATE_DISCONNECTED ||
	    state == AAUDIO_STREAM_STATE_CLOSED ||
	    state == AAUDIO_STREAM_STATE_UNINITIALIZED)
	{
		CloseStream();
		OpenStream();
	}
	else if (state == AAUDIO_STREAM_STATE_PAUSED ||
	         state == AAUDIO_STREAM_STATE_PAUSING ||
	         state == AAUDIO_STREAM_STATE_STOPPED ||
	         state == AAUDIO_STREAM_STATE_STOPPING ||
	         state == AAUDIO_STREAM_STATE_OPEN)
	{
		if (AAudioStream_requestStart(stream) == AAUDIO_OK)
			streamActive.store(true, std::memory_order_release);
	}
}

void AndroidSound::ReopenStream()
{
	std::lock_guard<std::mutex> lock(streamMutex);
	if (!initialized.load(std::memory_order_acquire))
		return;
	needRestart.store(false, std::memory_order_release);
	CloseStream();
	if (!muted.load(std::memory_order_acquire))
		OpenStream();
}

bool AndroidSound::OpenStream()
{
	AAudioStreamBuilder* builder = nullptr;
	aaudio_result_t res = AAudio_createStreamBuilder(&builder);
	if (res != AAUDIO_OK || !builder)
	{
		__android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "AAudio_createStreamBuilder failed: %d", res);
		return false;
	}

	AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
	AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
	AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
	AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
	AAudioStreamBuilder_setContentType(builder, AAUDIO_CONTENT_TYPE_MUSIC);
	AAudioStreamBuilder_setSessionId(builder, AAUDIO_SESSION_ID_ALLOCATE);
	AAudioStreamBuilder_setSampleRate(builder, static_cast<int32_t>(sampleRate));
	AAudioStreamBuilder_setChannelCount(builder, 2);
	AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
	AAudioStreamBuilder_setDataCallback(builder, DataCallback, this);
	AAudioStreamBuilder_setErrorCallback(builder, ErrorCallback, this);

	AAudioStream* newStream = nullptr;
	res = AAudioStreamBuilder_openStream(builder, &newStream);
	AAudioStreamBuilder_delete(builder);

	if (res != AAUDIO_OK || !newStream)
	{
		__android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "AAudioStreamBuilder_openStream failed: %d", res);
		streamActive.store(false, std::memory_order_release);
		return false;
	}

	actualSampleRate = AAudioStream_getSampleRate(newStream);
	if (actualSampleRate <= 0)
		actualSampleRate = static_cast<int32_t>(sampleRate);
	baseRatio = static_cast<double>(sampleRate) / static_cast<double>(actualSampleRate);

	int32_t framesPerBurst = AAudioStream_getFramesPerBurst(newStream);
	if (framesPerBurst > 0)
		AAudioStream_setBufferSizeInFrames(newStream, framesPerBurst * 4);
	int32_t bufSize = AAudioStream_getBufferSizeInFrames(newStream);
	int tgt = std::max<int>(kDefaultTargetFrames, framesPerBurst * 6);
	targetFrames.store(tgt, std::memory_order_relaxed);

	// Reset consumer DSP state cleanly before starting callback thread
	UpdateFilterCoeffs(actualSampleRate);
	fracPos = 0.0;
	smoothedErr = 0.0f;
	currentDrcRatio = static_cast<float>(baseRatio);
	dcPrevInL = dcPrevInR = 0.0f;
	dcPrevOutL = dcPrevOutR = 0.0f;
	shelfStateL = shelfStateR = 0.0f;
	lpf1Z1L = lpf1Z2L = lpf1Z1R = lpf1Z2R = 0.0f;
	lpf2Z1L = lpf2Z2L = lpf2Z1R = lpf2Z2R = 0.0f;
	monoHpfLpState = 0.0f;
	monoBpZ1 = monoBpZ2 = 0.0f;
	monoConeZ1 = monoConeZ2 = 0.0f;
	lastOutL = lastOutR = 0.0f;
	fadeInPos = 0;
	wasUnderrun = true;

	stream = newStream;
	res = AAudioStream_requestStart(stream);
	if (res != AAUDIO_OK)
	{
		__android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "AAudioStream_requestStart failed: %d", res);
		streamActive.store(false, std::memory_order_release);
		return false;
	}

	streamActive.store(true, std::memory_order_release);
	__android_log_print(ANDROID_LOG_ERROR, LOG_TAG,
		"AAudio opened: reqRate=%u actualRate=%d burst=%d bufSize=%d target=%d baseRatio=%.5f deviceId=%d sessionId=%d",
		sampleRate, actualSampleRate, framesPerBurst, bufSize, tgt, baseRatio,
		AAudioStream_getDeviceId(newStream), AAudioStream_getSessionId(newStream));
	return true;
}

void AndroidSound::CloseStream()
{
	streamActive.store(false, std::memory_order_release);
	if (stream)
	{
		AAudioStream_requestStop(stream);
		AAudioStream_close(stream);
		stream = nullptr;
	}
}

aaudio_data_callback_result_t AndroidSound::DataCallback(
	AAudioStream*, void* userData, void* audioData, int32_t numFrames)
{
	auto* self = static_cast<AndroidSound*>(userData);
	auto* out = static_cast<int16_t*>(audioData);
	if (!self || numFrames <= 0)
		return AAUDIO_CALLBACK_RESULT_CONTINUE;

	self->callbackCount.fetch_add(1, std::memory_order_relaxed);

	const bool isMuted = self->muted.load(std::memory_order_acquire) ||
	                     !self->initialized.load(std::memory_order_acquire);

	if (self->flushRequested.exchange(false, std::memory_order_acq_rel) || isMuted)
	{
		const uint32_t w = self->writeIdx.load(std::memory_order_acquire);
		self->readIdx.store(w, std::memory_order_release);
		self->fracPos = 0.0;
		self->smoothedErr = 0.0f;
		self->wasUnderrun = true;
		self->fadeInPos = 0;

		float l = self->lastOutL;
		float r = self->lastOutR;
		for (int32_t i = 0; i < numFrames; ++i)
		{
			l *= 0.92f;
			r *= 0.92f;
			out[i * 2] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(l * 32767.0f)), -32768, 32767));
			out[i * 2 + 1] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(r * 32767.0f)), -32768, 32767));
		}
		self->lastOutL = (std::fabs(l) < 1e-5f) ? 0.0f : l;
		self->lastOutR = (std::fabs(r) < 1e-5f) ? 0.0f : r;
		return AAUDIO_CALLBACK_RESULT_CONTINUE;
	}

	uint32_t r = self->readIdx.load(std::memory_order_relaxed);
	const uint32_t w = self->writeIdx.load(std::memory_order_acquire);
	uint32_t avail = w - r;

	const int tgt = self->targetFrames.load(std::memory_order_relaxed);
	if (tgt > 0 && avail >= 4u)
	{
		float err = (static_cast<float>(avail) - static_cast<float>(tgt)) / static_cast<float>(tgt);
		err = std::clamp(err, -1.0f, 1.0f);
		self->smoothedErr = self->smoothedErr * 0.995f + err * 0.005f;
	}
	const double drcAdjust = std::clamp(static_cast<double>(self->smoothedErr) * 0.010, -0.010, 0.010);
	const double step = self->baseRatio * (1.0 + drcAdjust);
	self->diagDrcRatio.store(static_cast<float>(step), std::memory_order_relaxed);

	const int16_t* ring = self->ringBuffer.data();
	constexpr float kInv32768 = 1.0f / 32768.0f;
	constexpr float kDcAlpha = 0.9993f; // ~5.3 Hz @ 48kHz

	float peak = 0.0f;
	double frac = self->fracPos;
	float prevInL = self->dcPrevInL;
	float prevInR = self->dcPrevInR;
	float prevOutL = self->dcPrevOutL;
	float prevOutR = self->dcPrevOutR;
	float shL = self->shelfStateL;
	float shR = self->shelfStateR;
	const float shAlpha = self->shelfAlpha;
	const float b10 = self->lpf1B0, b11 = self->lpf1B1, b12 = self->lpf1B2, a11 = self->lpf1A1, a12 = self->lpf1A2;
	const float b20 = self->lpf2B0, b21 = self->lpf2B1, b22 = self->lpf2B2, a21 = self->lpf2A1, a22 = self->lpf2A2;
	float z11L = self->lpf1Z1L, z12L = self->lpf1Z2L, z11R = self->lpf1Z1R, z12R = self->lpf1Z2R;
	float z21L = self->lpf2Z1L, z22L = self->lpf2Z2L, z21R = self->lpf2Z1R, z22R = self->lpf2Z2R;
	const float mHpAlpha = self->monoHpfAlpha;
	float mHpLp = self->monoHpfLpState;
	const float mbpB0 = self->monoBpB0, mbpB2 = self->monoBpB2, mbpA1 = self->monoBpA1, mbpA2 = self->monoBpA2;
	float mbpZ1 = self->monoBpZ1, mbpZ2 = self->monoBpZ2;
	const float mcB0 = self->monoConeB0, mcB1 = self->monoConeB1, mcB2 = self->monoConeB2, mcA1 = self->monoConeA1, mcA2 = self->monoConeA2;
	float mcZ1 = self->monoConeZ1, mcZ2 = self->monoConeZ2;
	const bool useWarmLpf = self->warmLpfEnabled.load(std::memory_order_relaxed);
	const bool useMono = self->monoEnabled.load(std::memory_order_relaxed);
	float lastL = self->lastOutL;
	float lastR = self->lastOutR;
	int fadePos = self->fadeInPos;

	bool didUnderrun = false;
	const uint32_t rebufferThreshold = std::max<uint32_t>(256u, tgt > 0 ? static_cast<uint32_t>(tgt / 2) : 1024u);

	if (self->wasUnderrun && avail < rebufferThreshold)
	{
		// Stay smoothly silenced until ring refills to half-target to prevent underrun chatter.
		didUnderrun = (avail == 0u);
		for (int32_t i = 0; i < numFrames; ++i)
		{
			lastL *= 0.94f;
			lastR *= 0.94f;
			prevOutL = lastL;
			prevOutR = lastR;
			out[i * 2] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(lastL * 32767.0f)), -32768, 32767));
			out[i * 2 + 1] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(lastR * 32767.0f)), -32768, 32767));
		}
		self->lastOutL = (std::fabs(lastL) < 1e-5f) ? 0.0f : lastL;
		self->lastOutR = (std::fabs(lastR) < 1e-5f) ? 0.0f : lastR;
		self->dcPrevOutL = prevOutL;
		self->dcPrevOutR = prevOutR;
		if (didUnderrun)
			self->underrunCount.fetch_add(1, std::memory_order_relaxed);
		return AAUDIO_CALLBACK_RESULT_CONTINUE;
	}
	if (self->wasUnderrun)
	{
		self->wasUnderrun = false;
		fadePos = 0;
	}

	for (int32_t i = 0; i < numFrames; ++i)
	{
		if (avail >= 4u && !self->wasUnderrun)
		{

			// 4-point Hermite indices
			const uint32_t i0 = (r) & kRingMask;
			const uint32_t i1 = (r + 1u) & kRingMask;
			const uint32_t i2 = (r + 2u) & kRingMask;
			const uint32_t i3 = (r + 3u) & kRingMask;

			const float t = static_cast<float>(frac);
			float xL = Hermite4(
				ring[i0 * 2] * kInv32768,
				ring[i1 * 2] * kInv32768,
				ring[i2 * 2] * kInv32768,
				ring[i3 * 2] * kInv32768, t);
			float xR = Hermite4(
				ring[i0 * 2 + 1] * kInv32768,
				ring[i1 * 2 + 1] * kInv32768,
				ring[i2 * 2 + 1] * kInv32768,
				ring[i3 * 2 + 1] * kInv32768, t);

			// 1st-order DC blocker
			float yL = xL - prevInL + kDcAlpha * prevOutL;
			float yR = xR - prevInR + kDcAlpha * prevOutR;
			prevInL = xL;
			prevInR = xR;
			prevOutL = yL;
			prevOutR = yR;

			// Always advance Warm Analog LPF (360Hz +4.8dB warm shelf + 4-pole 24dB/oct 3.6kHz LPF + analog saturation)
			shL += shAlpha * (yL - shL);
			shR += shAlpha * (yR - shR);
			const float warmInL = (yL + 0.85f * shL) * 0.84f;
			const float warmInR = (yR + 0.85f * shR) * 0.84f;
			const float s1L = b10 * warmInL + z11L;
			z11L = b11 * warmInL - a11 * s1L + z12L;
			z12L = b12 * warmInL - a12 * s1L;
			const float s2L = b20 * s1L + z21L;
			z21L = b21 * s1L - a21 * s2L + z22L;
			z22L = b22 * s1L - a22 * s2L;

			const float s1R = b10 * warmInR + z11R;
			z11R = b11 * warmInR - a11 * s1R + z12R;
			z12R = b12 * warmInR - a12 * s1R;
			const float s2R = b20 * s1R + z21R;
			z21R = b21 * s1R - a21 * s2R + z22R;
			z22R = b22 * s1R - a22 * s2R;

			if (useWarmLpf)
			{
				yL = std::tanh(s2L * 1.32f) * 0.90f;
				yR = std::tanh(s2R * 1.32f) * 0.90f;
			}

			// Always advance X68000 internal 7cm chassis mono speaker filter for click-free toggling
			const float monoSum = (yL + yR) * 0.50f;
			mHpLp += mHpAlpha * (monoSum - mHpLp);
			const float cabHp = monoSum - mHpLp;
			const float boxMid = mbpB0 * cabHp + mbpZ1;
			mbpZ1 = -mbpA1 * boxMid + mbpZ2;
			mbpZ2 = mbpB2 * cabHp - mbpA2 * boxMid;
			const float cabMix = cabHp + 0.95f * boxMid;
			const float coneOut = mcB0 * cabMix + mcZ1;
			mcZ1 = mcB1 * cabMix - mcA1 * coneOut + mcZ2;
			mcZ2 = mcB2 * cabMix - mcA2 * coneOut;

			if (useMono)
			{
				const float spk = std::tanh(coneOut * 1.05f) * 0.78f;
				yL = spk;
				yR = spk;
			}

			// Smooth analog soft-knee saturation guard above 0.90 (-0.9 dBFS)
			auto softClip = [](float s) -> float {
				const float as = std::fabs(s);
				if (as > 0.90f)
					return std::copysign(0.90f + 0.095f * std::tanh((as - 0.90f) / 0.095f), s);
				return s;
			};
			yL = softClip(yL);
			yR = softClip(yR);

			if (fadePos < kFadeSamples)
			{
				const float g = static_cast<float>(fadePos + 1) / static_cast<float>(kFadeSamples);
				yL *= g;
				yR *= g;
				++fadePos;
			}

			lastL = yL;
			lastR = yR;

			const float p = std::max(std::fabs(yL), std::fabs(yR));
			if (p > peak) peak = p;

			out[i * 2] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(yL * 32767.0f)), -32768, 32767));
			out[i * 2 + 1] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(yR * 32767.0f)), -32768, 32767));

			frac += step;
			const uint32_t adv = static_cast<uint32_t>(frac);
			if (adv > 0u)
			{
				frac -= static_cast<double>(adv);
				const uint32_t safeAdv = std::min(adv, avail);
				r += safeAdv;
				avail -= safeAdv;
			}
		}
		else
		{
			// Smooth exponential decay on underrun to avoid clicks
			didUnderrun = true;
			self->wasUnderrun = true;
			lastL *= 0.94f;
			lastR *= 0.94f;
			prevOutL = lastL;
			prevOutR = lastR;
			out[i * 2] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(lastL * 32767.0f)), -32768, 32767));
			out[i * 2 + 1] = static_cast<int16_t>(std::clamp(static_cast<int>(std::lrintf(lastR * 32767.0f)), -32768, 32767));
		}
	}

	self->readIdx.store(r, std::memory_order_release);
	self->fracPos = frac;
	self->dcPrevInL = prevInL;
	self->dcPrevInR = prevInR;
	self->dcPrevOutL = prevOutL;
	self->dcPrevOutR = prevOutR;
	self->shelfStateL = shL;
	self->shelfStateR = shR;
	self->lpf1Z1L = z11L; self->lpf1Z2L = z12L; self->lpf1Z1R = z11R; self->lpf1Z2R = z12R;
	self->lpf2Z1L = z21L; self->lpf2Z2L = z22L; self->lpf2Z1R = z21R; self->lpf2Z2R = z22R;
	self->monoHpfLpState = mHpLp;
	self->monoBpZ1 = mbpZ1; self->monoBpZ2 = mbpZ2;
	self->monoConeZ1 = mcZ1; self->monoConeZ2 = mcZ2;
	self->lastOutL = lastL;
	self->lastOutR = lastR;
	self->fadeInPos = fadePos;

	if (didUnderrun)
		self->underrunCount.fetch_add(1, std::memory_order_relaxed);

	float prevPeak = self->peakLevel.load(std::memory_order_relaxed);
	if (peak > prevPeak)
		self->peakLevel.store(peak, std::memory_order_relaxed);

	return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void AndroidSound::ErrorCallback(AAudioStream*, void* userData, aaudio_result_t error)
{
	auto* self = static_cast<AndroidSound*>(userData);
	__android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "AAudio error callback: %d", error);
	if (self)
	{
		self->streamActive.store(false, std::memory_order_release);
		self->needRestart.store(true, std::memory_order_release);
	}
}
