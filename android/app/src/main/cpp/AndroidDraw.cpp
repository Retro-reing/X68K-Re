// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#include "AndroidDraw.h"
#include <algorithm>
#include <cstring>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

AndroidDraw::AndroidDraw()
	: width(768), height(512), frameSeq(0)
{
	rgbaBuffer.assign(static_cast<size_t>(width) * height * 4, 0);
	emuWriteBuffer.assign(static_cast<size_t>(width) * height * 4, 0);
}

void AndroidDraw::ClearFrame()
{
	std::lock_guard<std::mutex> lock(frameMutex);
	width = 768;
	height = 512;
	rgbaBuffer.assign(static_cast<size_t>(width) * height * 4, 0);
	frameSeq++;
}

void AndroidDraw::SubmitFrameRgb565(const void* data, int w, int h, size_t pitchBytes)
{
	if (!data || w <= 0 || h <= 0)
		return;

	if (pitchBytes == 0)
		pitchBytes = static_cast<size_t>(w) * 2;

	std::lock_guard<std::mutex> lock(frameMutex);
	width = w;
	height = h;
	const size_t pixelCount = static_cast<size_t>(w) * static_cast<size_t>(h);
	rgbaBuffer.resize(pixelCount * 4);

	const auto* srcBase = static_cast<const uint8_t*>(data);
	uint8_t* dst = rgbaBuffer.data();

	for (int y = 0; y < h; ++y)
	{
		const auto* row = reinterpret_cast<const uint16_t*>(srcBase + static_cast<size_t>(y) * pitchBytes);
		uint8_t* dstRow = dst + static_cast<size_t>(y) * static_cast<size_t>(w) * 4;
		for (int x = 0; x < w; ++x)
		{
			uint16_t p = row[x];
			uint8_t r = static_cast<uint8_t>((p >> 11) & 0x1f);
			uint8_t g = static_cast<uint8_t>((p >> 5) & 0x3f);
			uint8_t b = static_cast<uint8_t>(p & 0x1f);
			dstRow[x * 4 + 0] = static_cast<uint8_t>((r << 3) | (r >> 2));
			dstRow[x * 4 + 1] = static_cast<uint8_t>((g << 2) | (g >> 4));
			dstRow[x * 4 + 2] = static_cast<uint8_t>((b << 3) | (b >> 2));
			dstRow[x * 4 + 3] = 255;
		}
	}

	frameSeq++;
}

void AndroidDraw::SubmitFrameRgb32(const uint32_t* data, int w, int h, size_t rowPixels, float rScale, float gScale, float bScale)
{
	if (!data || w <= 0 || h <= 0)
		return;

	if (rowPixels == 0)
		rowPixels = static_cast<size_t>(w);

	auto clampByte = [](float v) -> uint32_t {
		if (v <= 0.0f) return 0u;
		if (v >= 1.0f) return 255u;
		return static_cast<uint32_t>(v * 255.0f + 0.5f);
	};
	const uint32_t rs = clampByte(rScale);
	const uint32_t gs = clampByte(gScale);
	const uint32_t bs = clampByte(bScale);

	const size_t pixelCount = static_cast<size_t>(w) * static_cast<size_t>(h);
	const size_t byteCount = pixelCount * 4;
	if (emuWriteBuffer.size() != byteCount)
		emuWriteBuffer.resize(byteCount);

	auto* dst32 = reinterpret_cast<uint32_t*>(emuWriteBuffer.data());

	if (rs == 0u && gs == 0u && bs == 0u)
	{
		// X68000 monitor contrast = 0 blanking (prevents garbage/white noise during screen transitions)
		std::fill_n(dst32, pixelCount, 0xFF000000u);
	}
	else if (rs == 255u && gs == 255u && bs == 255u)
	{
#if defined(__aarch64__)
		const uint8x16_t vAlpha = vdupq_n_u8(0xFFu);
		for (int y = 0; y < h; ++y)
		{
			const uint8_t* srcRow = reinterpret_cast<const uint8_t*>(data + static_cast<size_t>(y) * rowPixels);
			uint8_t* dstRow = reinterpret_cast<uint8_t*>(dst32 + static_cast<size_t>(y) * static_cast<size_t>(w));
			int x = 0;
			for (; x + 16 <= w; x += 16)
			{
				uint8x16x4_t v = vld4q_u8(srcRow + x * 4);
				std::swap(v.val[0], v.val[2]);
				v.val[3] = vAlpha;
				vst4q_u8(dstRow + x * 4, v);
			}
			const uint32_t* src32 = reinterpret_cast<const uint32_t*>(srcRow);
			uint32_t* dstRow32 = reinterpret_cast<uint32_t*>(dstRow);
			for (; x < w; ++x)
			{
				const uint32_t p = src32[x];
				dstRow32[x] = ((p & 0x00FF0000u) >> 16) | (p & 0x0000FF00u) | ((p & 0x000000FFu) << 16) | 0xFF000000u;
			}
		}
#else
		for (int y = 0; y < h; ++y)
		{
			const uint32_t* row = data + static_cast<size_t>(y) * rowPixels;
			uint32_t* dstRow = dst32 + static_cast<size_t>(y) * static_cast<size_t>(w);
			for (int x = 0; x < w; ++x)
			{
				const uint32_t p = row[x];
				dstRow[x] = ((p & 0x00FF0000u) >> 16) | (p & 0x0000FF00u) | ((p & 0x000000FFu) << 16) | 0xFF000000u;
			}
		}
#endif
	}
	else
	{
		for (int y = 0; y < h; ++y)
		{
			const uint32_t* row = data + static_cast<size_t>(y) * rowPixels;
			uint32_t* dstRow = dst32 + static_cast<size_t>(y) * static_cast<size_t>(w);
			for (int x = 0; x < w; ++x)
			{
				const uint32_t p = row[x];
				const uint32_t r = (((p >> 16) & 0xFFu) * rs) >> 8;
				const uint32_t g = (((p >> 8) & 0xFFu) * gs) >> 8;
				const uint32_t b = ((p & 0xFFu) * bs) >> 8;
				dstRow[x] = r | (g << 8) | (b << 16) | 0xFF000000u;
			}
		}
	}

	{
		std::lock_guard<std::mutex> lock(frameMutex);
		width = w;
		height = h;
		std::swap(rgbaBuffer, emuWriteBuffer);
		frameSeq++;
	}
}

bool AndroidDraw::CopyLatestFrame(std::vector<uint8_t>& outRgba, int& outW, int& outH, uint64_t& lastSeq)
{
	std::lock_guard<std::mutex> lock(frameMutex);
	if (frameSeq == lastSeq || rgbaBuffer.empty())
		return false;

	outW = width;
	outH = height;
	outRgba = rgbaBuffer;
	lastSeq = frameSeq;
	return true;
}
