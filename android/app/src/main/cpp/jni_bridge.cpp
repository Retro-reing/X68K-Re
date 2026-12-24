// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#include <jni.h>
#include <string>

#include "AndroidCore.h"
#include "GLRenderer.h"

namespace {

GLRenderer& GetRenderer()
{
	static GLRenderer renderer;
	return renderer;
}

std::string JStringToStd(JNIEnv* env, jstring js)
{
	if (!js) return "";
	const char* chars = env->GetStringUTFChars(js, nullptr);
	if (!chars) return "";
	std::string res(chars);
	env->ReleaseStringUTFChars(js, chars);
	return res;
}

} // namespace

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeInit(JNIEnv* env, jclass, jstring romDir, jstring saveDir)
{
	std::string rdir = JStringToStd(env, romDir);
	std::string sdir = JStringToStd(env, saveDir);
	return AndroidCore::Instance().Init(rdir.c_str(), sdir.c_str()) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetRomDir(JNIEnv* env, jclass, jstring romDir)
{
	std::string dir = JStringToStd(env, romDir);
	AndroidCore::Instance().SetRomDir(dir.c_str());
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeReloadRomsAndReset(JNIEnv*, jclass)
{
	AndroidCore::Instance().ReloadRomsAndReset();
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeShutdown(JNIEnv*, jclass)
{
	AndroidCore::Instance().Cleanup();
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeReset(JNIEnv*, jclass)
{
	AndroidCore::Instance().Reset();
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetPaused(JNIEnv*, jclass, jboolean paused)
{
	AndroidCore::Instance().SetPaused(paused == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetFastForward(JNIEnv*, jclass, jboolean ff)
{
	AndroidCore::Instance().SetFastForward(ff == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetSpeedMode(JNIEnv*, jclass, jint mode)
{
	AndroidCore::Instance().SetSpeedMode(mode);
}

JNIEXPORT jint JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeGetActualSpeedX100(JNIEnv*, jclass)
{
	return static_cast<jint>(AndroidCore::Instance().GetActualSpeedX100());
}

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeMountFdd(JNIEnv* env, jclass, jint drive, jstring path, jboolean readOnly)
{
	std::string p = JStringToStd(env, path);
	return AndroidCore::Instance().MountFdd(drive, p.c_str(), readOnly == JNI_TRUE) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeUnmountFdd(JNIEnv*, jclass, jint drive)
{
	return AndroidCore::Instance().UnmountFdd(drive) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeMountHdd(JNIEnv* env, jclass, jint slot, jstring path)
{
	std::string p = JStringToStd(env, path);
	return AndroidCore::Instance().MountHdd(slot, p.c_str()) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeUnmountHdd(JNIEnv*, jclass, jint slot)
{
	return AndroidCore::Instance().UnmountHdd(slot) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSaveSnapshot(JNIEnv* env, jclass, jstring path)
{
	std::string p = JStringToStd(env, path);
	return AndroidCore::Instance().SaveSnapshot(p.c_str()) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeLoadSnapshot(JNIEnv* env, jclass, jstring path)
{
	std::string p = JStringToStd(env, path);
	return AndroidCore::Instance().LoadSnapshot(p.c_str()) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetMachineConfig(
	JNIEnv*, jclass,
	jint cpuClockMhz,
	jint ramSizeMb,
	jint cpuCore,
	jint midiMode,
	jboolean adpcmLpf,
	jboolean adjustFrameRates,
	jboolean bgSpriteDefer)
{
	AndroidCore::Instance().SetMachineConfig(
		cpuClockMhz, ramSizeMb, cpuCore, midiMode,
		adpcmLpf == JNI_TRUE, adjustFrameRates == JNI_TRUE, bgSpriteDefer == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetAudioConfig(
	JNIEnv*, jclass,
	jboolean warmLpf,
	jboolean monoOutput)
{
	AndroidCore::Instance().SetAudioConfig(warmLpf == JNI_TRUE, monoOutput == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetUdFontConfig(
	JNIEnv* env, jclass,
	jboolean enabled,
	jstring fontPath)
{
	std::string p = JStringToStd(env, fontPath);
	AndroidCore::Instance().SetUdFontConfig(enabled == JNI_TRUE, p.c_str());
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetKey(JNIEnv*, jclass, jint source, jint scancode, jboolean pressed)
{
	AndroidCore::Instance().SetKey(source, scancode, pressed == JNI_TRUE);
}

JNIEXPORT jboolean JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeToggleLockKey(JNIEnv*, jclass, jint scancode)
{
	return AndroidCore::Instance().ToggleLockKey(scancode) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeClearKeys(JNIEnv*, jclass, jint source)
{
	AndroidCore::Instance().ClearKeys(source);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetPadMask(JNIEnv*, jclass, jint mask)
{
	AndroidCore::Instance().SetPadMask(mask);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetJoypadType(JNIEnv*, jclass, jint type)
{
	AndroidCore::Instance().SetJoypadType(type);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetCyberStickState(
	JNIEnv*, jclass,
	jint stickX,
	jint stickY,
	jint throttle,
	jint buttons)
{
	AndroidCore::Instance().SetCyberStickState(stickX, stickY, throttle, buttons);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetMouseEnabled(JNIEnv*, jclass, jboolean enabled)
{
	AndroidCore::Instance().SetMouseEnabled(enabled == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeAddMouseDelta(JNIEnv*, jclass, jint dx, jint dy)
{
	AndroidCore::Instance().AddMouseDelta(dx, dy);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetMouseButtons(JNIEnv*, jclass, jint btnMask)
{
	AndroidCore::Instance().SetMouseButtons(btnMask);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeEnsureAudioActive(JNIEnv*, jclass)
{
	AndroidCore::Instance().EnsureAudioActive();
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeReopenAudio(JNIEnv*, jclass)
{
	AndroidCore::Instance().ReopenAudio();
}

JNIEXPORT jint JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeGetStatusFlags(JNIEnv*, jclass)
{
	return static_cast<jint>(AndroidCore::Instance().GetStatusFlags());
}

JNIEXPORT jint JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeGetRomStatus(JNIEnv*, jclass)
{
	return static_cast<jint>(AndroidCore::Instance().GetRomStatus());
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeGlSurfaceCreated(JNIEnv*, jclass)
{
	GetRenderer().OnSurfaceCreated();
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeGlSurfaceChanged(JNIEnv*, jclass, jint width, jint height)
{
	GetRenderer().OnSurfaceChanged(width, height);
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeGlDrawFrame(JNIEnv*, jclass)
{
	GetRenderer().OnDrawFrame(AndroidCore::Instance().GetDraw());
}

JNIEXPORT void JNICALL
Java_com_x68kre_clean_X68kCleanNative_nativeSetShaderParams(
	JNIEnv*, jclass,
	jint filterId,
	jint aspectMode,
	jfloat scanlineStrength,
	jfloat vignetteStrength,
	jfloat aberrationPx,
	jfloat curvatureAmount,
	jfloat sharpness,
	jfloat maskStrength,
	jboolean smoothstepEnabled,
	jfloat scanlineNativeHeight)
{
	ShaderParams p;
	p.filterId = filterId;
	p.aspectMode = aspectMode;
	p.scanlineStrength = scanlineStrength;
	p.vignetteStrength = vignetteStrength;
	p.aberrationPx = aberrationPx;
	p.curvatureAmount = curvatureAmount;
	p.sharpness = sharpness;
	p.maskStrength = maskStrength;
	p.smoothstepEnabled = (smoothstepEnabled == JNI_TRUE);
	p.scanlineNativeHeight = scanlineNativeHeight;
	GetRenderer().SetParams(p);
}

} // extern "C"
