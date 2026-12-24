// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#pragma once

#include "AndroidDraw.h"
#include "AndroidSound.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

class AndroidOsd;
class running_machine;

class AndroidCore
{
public:
	static constexpr int ROM_IPL   = 1 << 0;
	static constexpr int ROM_CG    = 1 << 1;
	static constexpr int ROM_SC55  = 1 << 2;
	static constexpr int ROM_MT32  = 1 << 3;
	static constexpr int ROM_CM32L = 1 << 4;

	static constexpr int STATUS_FD1_ACTIVE   = 1 << 0;
	static constexpr int STATUS_FD2_ACTIVE   = 1 << 1;
	static constexpr int STATUS_HDD_ACTIVE   = 1 << 2;
	static constexpr int STATUS_FD1_MOUNTED  = 1 << 3;
	static constexpr int STATUS_FD2_MOUNTED  = 1 << 4;
	static constexpr int STATUS_HDD_MOUNTED  = 1 << 5;
	static constexpr int STATUS_CAPS_LED     = 1 << 6;
	static constexpr int STATUS_KANA_LED     = 1 << 7;
	static constexpr int STATUS_PAUSED       = 1 << 8;
	static constexpr int STATUS_FAST_FORWARD = 1 << 9;
	static constexpr int STATUS_CORE_BOOTED  = 1 << 10;
	static constexpr int STATUS_SKIP_MODE    = 1 << 11;

	static constexpr int SPEED_NORMAL    = 0;
	static constexpr int SPEED_FF_2X_BGM = 1;
	static constexpr int SPEED_SKIP_MAX  = 2;

	static AndroidCore& Instance();

	bool Init(const char* romDir, const char* saveDir);
	void SetRomDir(const char* romDir);
	void ReloadRomsAndReset();
	void Cleanup();

	void Reset();
	void SetPaused(bool paused);
	void SetFastForward(bool ff);
	void SetSpeedMode(int mode);
	int GetActualSpeedX100() const;

	bool MountFdd(int drive, const char* path, bool readOnly);
	bool UnmountFdd(int drive);
	bool MountHdd(int slot, const char* path);
	bool UnmountHdd(int slot);

	bool SaveSnapshot(const char* path);
	bool LoadSnapshot(const char* path);

	void SetMachineConfig(
		int cpuClockMhz,
		int ramSizeMb,
		int cpuCore,
		int midiMode,
		bool adpcmLpf,
		bool adjustFrameRates,
		bool bgSpriteDefer);
	void SetAudioConfig(bool warmLpf, bool monoOutput);
	void SetUdFontConfig(bool enabled, const char* path);

	void SetKey(int source, int scancode, bool pressed);
	bool ToggleLockKey(int scancode);
	void ClearKeys(int source);
	void SetPadMask(int mask);
	void SetJoypadType(int type);
	void SetCyberStickState(int stickX, int stickY, int throttle, int buttons);
	void SetMouseEnabled(bool enabled);
	void AddMouseDelta(int dx, int dy);
	void SetMouseButtons(int btnMask);

	void EnsureAudioActive();
	void ReopenAudio();

	int GetStatusFlags() const;
	int GetRomStatus() const;

	AndroidDraw* GetDraw() { return &m_draw; }

private:
	AndroidCore() = default;
	~AndroidCore();

	void StartEmuThread();
	void StopEmuThread();
	void EmuThreadMain();
	void SyncKeysToOsd();
	void CheckRomsLocked();

	mutable std::mutex stateMutex;
	std::string m_romDir;
	std::string m_saveDir;
	int m_romStatus = 0;

	AndroidDraw m_draw;
	AndroidSound m_sound;
	AndroidOsd* m_osd = nullptr;
	running_machine* m_machine = nullptr;
	mutable std::mutex machinePtrMutex;

	std::mutex threadLifecycleMutex;
	std::thread emuThread;
	std::atomic<bool> threadRunning{ false };
	std::atomic<bool> stopRequested{ false };
	std::atomic<bool> restartRequested{ false };
	std::atomic<bool> paused{ false };
	std::atomic<int> speedMode{ SPEED_NORMAL };
	std::atomic<int> actualSpeedX100{ 100 };
	std::atomic<int> joypadType{ 0 };

	// Merged keyboard state (touch + hardware)
	std::mutex keyMutex;
	uint8_t keyState[2][128]{};
	bool lockCaps = false;
	bool lockKana = false;

	std::string mountedFddPath[2];
	bool mountedFddRo[2]{ false, false };
	std::string mountedHddPath[2];
	bool m_scsiBusActive = false;
	int m_ramSizeMb = 12;
	int m_cpuClockMhz = 10;
	bool m_udFontEnabled = false;
	std::string m_udFontPath;
};
