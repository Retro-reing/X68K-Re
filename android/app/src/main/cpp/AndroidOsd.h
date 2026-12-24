// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#pragma once

#include "emu.h"
#include "main.h"
#include "osdepend.h"
#include "interface/audio.h"
#include "interface/inputdev.h"
#include "ui/uimain.h"

#include "AndroidDraw.h"
#include "AndroidSound.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <future>
#include <mutex>
#include <string>
#include <vector>

// Headless Android OSD implementation for the clean X68000 core.
// Zero SDL / Qt / desktop dependencies.
class AndroidOsd : public osd_interface
{
public:
	static constexpr int kMaxScancode = 128;

	AndroidOsd(AndroidDraw& draw, AndroidSound& sound);
	~AndroidOsd() override;

	// Called from AndroidCore / UI thread (lock-free or short mutex, never blocks on VM)
	void QueueKey(int scancode, bool pressed);
	void SyncAllKeys(const uint8_t merged[kMaxScancode]);
	void ClearKeys();
	void SetPadMask(int mask);
	void SetJoypadType(int type);
	void SetCyberStickState(int stickX, int stickY, int throttle, int buttons);
	void SetMouseEnabled(bool enabled);
	void AddMouseDelta(int dx, int dy);
	void SetMouseButtons(int btnMask);
	void QueueFddMount(int drive, const std::string& path, bool readOnly);
	std::future<bool> QueueFddMountWithFuture(int drive, const std::string& path, bool readOnly);
	void QueueFddUnmount(int drive);
	void SyncFddState();
	void QueueHddMount(int slot, const std::string& path);
	std::future<bool> QueueHddMountWithFuture(int slot, const std::string& path);
	void QueueHddUnmount(int slot);
	void SyncHddState();
	std::future<bool> QueueSaveStateWithFuture(const std::string& path);
	std::future<bool> QueueLoadStateWithFuture(const std::string& path);
	void SetSpeedMode(int mode);
	void SetCpuClockMhz(int mhz);
	void SetUdFontConfig(bool enabled, const std::string& path);
	void SetPaused(bool paused);
	void RequestSoftReset();

	bool IsFddMounted(int drive) const;
	bool IsFddActive(int drive) const;
	bool IsHddSlotMounted(int slot) const;
	bool IsHddMounted() const;
	bool IsHddActive() const;
	int GetActualSpeedX100() const { return actualSpeedX100.load(std::memory_order_relaxed); }
	bool IsCapsLedOn() const { return capsLed.load(std::memory_order_relaxed); }
	bool IsKanaLedOn() const { return kanaLed.load(std::memory_order_relaxed); }
	bool IsCoreBooted() const { return coreBooted.load(std::memory_order_relaxed); }

	// osd_interface overrides
	void init(running_machine& machine) override;
	void update(bool skip_redraw) override;
	void input_update(bool relative_reset) override;
	void check_osd_inputs() override;
	void set_verbose(bool print_verbose) override;

	void init_debugger() override;
	void wait_for_debugger(device_t& device, bool firststop) override;

	bool no_sound() override;
	bool sound_external_per_channel_volume() override;
	bool sound_split_streams_per_source() override;
	uint32_t sound_get_generation() override;
	osd::audio_info sound_get_information() override;
	uint32_t sound_stream_sink_open(uint32_t node, std::string name, uint32_t rate) override;
	uint32_t sound_stream_source_open(uint32_t node, std::string name, uint32_t rate) override;
	void sound_stream_close(uint32_t id) override;
	void sound_stream_sink_update(uint32_t id, const int16_t* buffer, int samples_this_frame) override;
	void sound_stream_source_update(uint32_t id, int16_t* buffer, int samples_this_frame) override;
	void sound_stream_set_volumes(uint32_t id, const std::vector<float>& db) override;
	void sound_begin_update() override;
	void sound_end_update() override;

	void customize_input_type_list(std::vector<input_type_entry>& typelist) override;

	// video overridables
	bool pace_frame(double emu_time_sec, int speed_factor, bool paused) override;
	void add_audio_to_recording(const int16_t* buffer, int samples_this_frame) override;
	std::vector<ui::menu_item> get_slider_list() override;

	osd_font::ptr font_alloc() override;
	bool get_font_families(std::string const& font_path, std::vector<std::pair<std::string, std::string>>& result) override;

	bool execute_command(const char* command) override;

	std::unique_ptr<osd::midi_input_port> create_midi_input(std::string_view name) override;
	std::unique_ptr<osd::midi_output_port> create_midi_output(std::string_view name) override;
	std::vector<osd::midi_port_info> list_midi_ports() override;

	std::unique_ptr<osd::network_device> open_network_device(int id, osd::network_handler& handler) override;
	std::vector<osd::network_device_info> list_network_devices() override;

	// Called when machine exits/shuts down
	void detach_machine();
	void MarkBooted() { coreBooted.store(true, std::memory_order_relaxed); }

	// Internal callbacks for MAME input polling
	static s32 GetKeyState(void* device_internal, void* item_internal);
	static s32 GetMouseAxisState(void* device_internal, void* item_internal);
	static s32 GetMouseButtonState(void* device_internal, void* item_internal);
	static s32 GetJoyAxisState(void* device_internal, void* item_internal);
	static s32 GetJoyHatState(void* device_internal, void* item_internal);
	static s32 GetJoyButtonState(void* device_internal, void* item_internal);

	// Output notifier callback
	static void OutputNotifier(void* param, osd::output_item const& item, s32 seconds, s64 attoseconds);

private:
	struct PendingFddOp
	{
		int drive = 0;
		bool mount = false;
		bool readOnly = false;
		std::string path;
		std::shared_ptr<std::promise<bool>> done;
	};

	struct PendingHddOp
	{
		int slot = 0;
		bool mount = false;
		std::string path;
		std::shared_ptr<std::promise<bool>> done;
	};

	struct PendingSaveOp
	{
		bool isLoad = false;
		std::string path;
		std::shared_ptr<std::promise<bool>> done;
	};

	void RegisterInputDevices(running_machine& machine);
	void ProcessPendingFddOps();
	void ProcessPendingHddOps();
	void ProcessPendingSaveOps();
	void CaptureFrame();

	AndroidDraw& m_draw;
	AndroidSound& m_sound;
	running_machine* m_machine = nullptr;
	render_target* m_target = nullptr;
	bool m_verbose = false;

	std::atomic<int> speedMode{ 0 };
	std::atomic<bool> speedModeDirty{ false };
	std::atomic<int> cpuClockMhz{ 10 };
	std::atomic<bool> cpuClockDirty{ false };
	std::mutex udFontMutex;
	bool pendingUdFontEnabled = false;
	std::string pendingUdFontPath;
	std::atomic<bool> udFontDirty{ false };
	std::atomic<int> actualSpeedX100{ 100 };

	// Audio-driven / debt-free pacing state (emu thread only)
	bool paceInit = false;
	double lastPaceEmuSec = 0.0;
	int64_t lastPaceWallNs = 0;
	bool speedInit = false;
	double lastSpeedEmuSec = 0.0;
	int64_t lastSpeedWallNs = 0;
	uint64_t lastSeenAudioCb = 0;
	int64_t lastAudioCbAdvanceNs = 0;
	double smoothedSpeedPct = 100.0;
	int64_t lastOcCheckNs = 0;
	int ocDynamicSkip = 0;

	// 2:1 audio decimation state for FF_2X_BGM (emu thread only)
	std::vector<int16_t> ffAudioBuf;
	bool ffCarryValid = false;
	int16_t ffCarryL = 0;
	int16_t ffCarryR = 0;

	// PerfDiag telemetry (emu thread only)
	int64_t lastPerfLogNs = 0;
	int64_t perfAccumEmuUs = 0;
	int64_t perfAccumBlitUs = 0;
	int64_t perfAccumWaitUs = 0;
	int64_t lastBlitUs = 0;
	int64_t lastPaceExitNs = 0;
	int perfTotalFrames = 0;
	int perfRenderedFrames = 0;
	std::atomic<bool> paused{ false };
	std::atomic<bool> pauseDirty{ false };
	std::atomic<bool> softResetPending{ false };
	std::atomic<bool> coreBooted{ false };
	std::atomic<bool> capsLed{ false };
	std::atomic<bool> kanaLed{ false };
	std::atomic<bool> fddMounted[4]{ false, false, false, false };
	std::atomic<bool> fddActive[2]{ false, false };
	int fddActiveHoldFrames[2]{ 0, 0 };
	std::atomic<bool> hddMounted[2]{ false, false };
	std::atomic<bool> hddActive{ false };
	int hddActiveHoldFrames = 0;

	// Thread-safe input staging (written by UI thread, drained by emu thread)
	std::mutex inputMutex;
	std::array<uint8_t, kMaxScancode> pendingKeys{};
	std::array<uint8_t, kMaxScancode> keyMinHoldFrames{};
	int pendingPadMask = 0;
	uint8_t pendingCyberX = 0x80;
	uint8_t pendingCyberY = 0x80;
	uint8_t pendingCyberThrottle = 0x80;
	uint16_t pendingCyberButtons = 0;
	bool pendingMouseEnabled = true;
	int pendingMouseDx = 0;
	int pendingMouseDy = 0;
	int pendingMouseButtons = 0;
	int mouseBtnMinHoldFrames[2]{ 0, 0 };

	// Emu-thread snapshot read by MAME input callbacks
	std::array<int32_t, kMaxScancode> keyState{};
	int32_t mouseDeltaX = 0;
	int32_t mouseDeltaY = 0;
	int32_t mouseButtons = 0;
	int32_t joyAxisX = 0;
	int32_t joyAxisY = 0;
	int32_t joyHatMask = 0;
	int32_t joyButtons = 0;
	std::atomic<int> joypadType{ 0 };

	// Pending FDD / HDD / savestate queues (processed on emu thread)
	std::mutex fddMutex;
	std::vector<PendingFddOp> pendingFddOps;
	std::vector<PendingHddOp> pendingHddOps;
	std::vector<PendingSaveOp> pendingSaveOps;

	// Audio stream tracking
	std::mutex audioStreamMutex;
	std::vector<osd::audio_info::stream_info> activeAudioStreams;
	std::atomic<uint32_t> audioGen{ 1 };
	uint32_t nextStreamId = 1;
};

class AndroidMameManager : public machine_manager
{
public:
	AndroidMameManager(emu_options& options, osd_interface& osd)
		: machine_manager(options, osd)
	{
		// Ensure http() always returns a valid inactive stub (machine.cpp:368 calls http()->clear()).
		start_http_server();
	}
	~AndroidMameManager() override = default;

	void setOnMachineReady(std::function<void(running_machine&)> cb)
	{
		m_onMachineReady = std::move(cb);
	}

	ui_manager* create_ui(running_machine& machine) override
	{
		m_ui = std::make_unique<ui_manager>(machine);
		return m_ui.get();
	}

	void ui_initialize(running_machine& machine) override
	{
		if (m_onMachineReady)
			m_onMachineReady(machine);
	}

private:
	std::unique_ptr<ui_manager> m_ui;
	std::function<void(running_machine&)> m_onMachineReady;
};
