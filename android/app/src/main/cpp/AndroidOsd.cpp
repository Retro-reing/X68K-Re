// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#include "AndroidOsd.h"

#include "imagedev/floppy.h"
#include "imagedev/harddriv.h"
#include "bus/x68k/x68k_scsiext.h"
#include "sharp/x68k.h"
#include "sharp/x68k_hdc.h"
#include "input.h"
#include "ioport.h"
#include "render.h"
#include "screen.h"
#include "ui/uimain.h"
#include "osdcore.h"
#include "video.h"

#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

#define LOG_TAG "X68KCleanOSD"

namespace {

// Logcat sink for MAME osd_output
class AndroidLogOutput : public osd_output
{
public:
	void output_callback(osd_output_channel channel, util::format_argument_pack<char> const& args) override
	{
		int prio = ANDROID_LOG_INFO;
		switch (channel)
		{
		case OSD_OUTPUT_CHANNEL_ERROR:   prio = ANDROID_LOG_ERROR; break;
		case OSD_OUTPUT_CHANNEL_WARNING: prio = ANDROID_LOG_WARN; break;
		case OSD_OUTPUT_CHANNEL_INFO:    prio = ANDROID_LOG_INFO; break;
		case OSD_OUTPUT_CHANNEL_DEBUG:   prio = ANDROID_LOG_DEBUG; break;
		case OSD_OUTPUT_CHANNEL_VERBOSE: prio = ANDROID_LOG_VERBOSE; break;
		case OSD_OUTPUT_CHANNEL_LOG:     prio = ANDROID_LOG_DEBUG; break;
		default: break;
		}
		std::string msg = util::string_format(args);
		if (!msg.empty())
		{
			__android_log_print(prio, LOG_TAG, "%s", msg.c_str());
		}
	}
};

AndroidLogOutput g_logOutput;

// RetroPad bit indices matching X68kCleanNative.kt
constexpr int RPAD_B = 0;
constexpr int RPAD_Y = 1;
constexpr int RPAD_SELECT = 2;
constexpr int RPAD_START = 3;
constexpr int RPAD_UP = 4;
constexpr int RPAD_DOWN = 5;
constexpr int RPAD_LEFT = 6;
constexpr int RPAD_RIGHT = 7;
constexpr int RPAD_A = 8;
constexpr int RPAD_X = 9;
constexpr int RPAD_L = 10;
constexpr int RPAD_R = 11;

struct KeyMapEntry
{
	int scancode;
	const char* name;
	input_item_id itemId;
};

// X68000 keyboard scancodes (0x01..0x73) mapped to MAME ITEM_ID_* matching x68k_kbd.cpp
constexpr KeyMapEntry kX68kKeyMap[] =
{
	{ 0x01, "ESC",       ITEM_ID_ESC },
	{ 0x02, "1",         ITEM_ID_1 },
	{ 0x03, "2",         ITEM_ID_2 },
	{ 0x04, "3",         ITEM_ID_3 },
	{ 0x05, "4",         ITEM_ID_4 },
	{ 0x06, "5",         ITEM_ID_5 },
	{ 0x07, "6",         ITEM_ID_6 },
	{ 0x08, "7",         ITEM_ID_7 },
	{ 0x09, "8",         ITEM_ID_8 },
	{ 0x0A, "9",         ITEM_ID_9 },
	{ 0x0B, "0",         ITEM_ID_0 },
	{ 0x0C, "MINUS",     ITEM_ID_MINUS },
	{ 0x0D, "CARET",     ITEM_ID_EQUALS },
	{ 0x0E, "YEN",       ITEM_ID_TILDE },
	{ 0x0F, "BS",        ITEM_ID_BACKSPACE },
	{ 0x10, "TAB",       ITEM_ID_TAB },
	{ 0x11, "Q",         ITEM_ID_Q },
	{ 0x12, "W",         ITEM_ID_W },
	{ 0x13, "E",         ITEM_ID_E },
	{ 0x14, "R",         ITEM_ID_R },
	{ 0x15, "T",         ITEM_ID_T },
	{ 0x16, "Y",         ITEM_ID_Y },
	{ 0x17, "U",         ITEM_ID_U },
	{ 0x18, "I",         ITEM_ID_I },
	{ 0x19, "O",         ITEM_ID_O },
	{ 0x1A, "P",         ITEM_ID_P },
	{ 0x1B, "AT",        ITEM_ID_OPENBRACE },
	{ 0x1C, "LBRACKET",  ITEM_ID_CLOSEBRACE },
	{ 0x1D, "RETURN",    ITEM_ID_ENTER },
	{ 0x1E, "A",         ITEM_ID_A },
	{ 0x1F, "S",         ITEM_ID_S },
	{ 0x20, "D",         ITEM_ID_D },
	{ 0x21, "F",         ITEM_ID_F },
	{ 0x22, "G",         ITEM_ID_G },
	{ 0x23, "H",         ITEM_ID_H },
	{ 0x24, "J",         ITEM_ID_J },
	{ 0x25, "K",         ITEM_ID_K },
	{ 0x26, "L",         ITEM_ID_L },
	{ 0x27, "SEMICOLON", ITEM_ID_COLON },
	{ 0x28, "COLON",     ITEM_ID_QUOTE },
	{ 0x29, "RBRACKET",  ITEM_ID_BACKSLASH },
	{ 0x2A, "Z",         ITEM_ID_Z },
	{ 0x2B, "X",         ITEM_ID_X },
	{ 0x2C, "C",         ITEM_ID_C },
	{ 0x2D, "V",         ITEM_ID_V },
	{ 0x2E, "B",         ITEM_ID_B },
	{ 0x2F, "N",         ITEM_ID_N },
	{ 0x30, "M",         ITEM_ID_M },
	{ 0x31, "COMMA",     ITEM_ID_COMMA },
	{ 0x32, "PERIOD",    ITEM_ID_STOP },
	{ 0x33, "SLASH",     ITEM_ID_SLASH },
	{ 0x34, "UNDERSCORE",ITEM_ID_BACKSLASH2 },
	{ 0x35, "SPACE",     ITEM_ID_SPACE },
	{ 0x36, "HOME",      ITEM_ID_HOME },
	{ 0x37, "DEL",       ITEM_ID_DEL },
	{ 0x38, "ROLLUP",    ITEM_ID_PGUP },
	{ 0x39, "ROLLDN",    ITEM_ID_PGDN },
	{ 0x3A, "UNDO",      ITEM_ID_END },
	{ 0x3B, "LEFT",      ITEM_ID_LEFT },
	{ 0x3C, "UP",        ITEM_ID_UP },
	{ 0x3D, "RIGHT",     ITEM_ID_RIGHT },
	{ 0x3E, "DOWN",      ITEM_ID_DOWN },
	{ 0x3F, "CLR",       ITEM_ID_NUMLOCK },
	{ 0x40, "KP_SLASH",  ITEM_ID_SLASH_PAD },
	{ 0x41, "KP_MUL",    ITEM_ID_ASTERISK },
	{ 0x42, "KP_MINUS",  ITEM_ID_MINUS_PAD },
	{ 0x43, "KP_7",      ITEM_ID_7_PAD },
	{ 0x44, "KP_8",      ITEM_ID_8_PAD },
	{ 0x45, "KP_9",      ITEM_ID_9_PAD },
	{ 0x46, "KP_PLUS",   ITEM_ID_PLUS_PAD },
	{ 0x47, "KP_4",      ITEM_ID_4_PAD },
	{ 0x48, "KP_5",      ITEM_ID_5_PAD },
	{ 0x49, "KP_6",      ITEM_ID_6_PAD },
	{ 0x4B, "KP_1",      ITEM_ID_1_PAD },
	{ 0x4C, "KP_2",      ITEM_ID_2_PAD },
	{ 0x4D, "KP_3",      ITEM_ID_3_PAD },
	{ 0x4E, "KP_ENTER",  ITEM_ID_ENTER_PAD },
	{ 0x4F, "KP_0",      ITEM_ID_0_PAD },
	{ 0x51, "KP_DOT",    ITEM_ID_DEL_PAD },
	{ 0x54, "HELP",      ITEM_ID_F13 },
	{ 0x55, "XF1",       ITEM_ID_F11 },
	{ 0x56, "XF2",       ITEM_ID_F12 },
	{ 0x59, "XF5",       ITEM_ID_RALT },
	{ 0x5A, "KANA",      ITEM_ID_F14 },
	{ 0x5D, "CAPS",      ITEM_ID_CAPSLOCK },
	{ 0x5E, "INS",       ITEM_ID_INSERT },
	{ 0x5F, "HIRAGANA",  ITEM_ID_LALT },
	{ 0x60, "ZENKAKU",   ITEM_ID_RCONTROL },
	{ 0x61, "BREAK",     ITEM_ID_F15 },
	{ 0x62, "COPY",      ITEM_ID_F16 },
	{ 0x63, "F1",        ITEM_ID_F1 },
	{ 0x64, "F2",        ITEM_ID_F2 },
	{ 0x65, "F3",        ITEM_ID_F3 },
	{ 0x66, "F4",        ITEM_ID_F4 },
	{ 0x67, "F5",        ITEM_ID_F5 },
	{ 0x68, "F6",        ITEM_ID_F6 },
	{ 0x69, "F7",        ITEM_ID_F7 },
	{ 0x6A, "F8",        ITEM_ID_F8 },
	{ 0x6B, "F9",        ITEM_ID_F9 },
	{ 0x6C, "F10",       ITEM_ID_F10 },
	{ 0x70, "SHIFT",     ITEM_ID_LSHIFT },
	{ 0x71, "CTRL",      ITEM_ID_LCONTROL },
	{ 0x72, "OPT1",      ITEM_ID_PRTSCR },
	{ 0x73, "OPT2",      ITEM_ID_PAUSE },
};

} // namespace

AndroidOsd::AndroidOsd(AndroidDraw& draw, AndroidSound& sound)
	: m_draw(draw), m_sound(sound)
{
	osd_output::push(&g_logOutput);
}

AndroidOsd::~AndroidOsd()
{
	detach_machine();
	osd_output::pop(&g_logOutput);
}

void AndroidOsd::detach_machine()
{
	{
		std::lock_guard<std::mutex> lock(fddMutex);
		for (auto& op : pendingFddOps)
		{
			if (op.done)
				op.done->set_value(false);
		}
		pendingFddOps.clear();
		for (auto& hop : pendingHddOps)
		{
			if (hop.done)
				hop.done->set_value(false);
		}
		pendingHddOps.clear();
		for (auto& sop : pendingSaveOps)
		{
			if (sop.done)
				sop.done->set_value(false);
		}
		pendingSaveOps.clear();
	}
	if (m_machine && m_target)
	{
		m_machine->render().target_free(m_target);
		m_target = nullptr;
	}
	m_machine = nullptr;
	coreBooted.store(false, std::memory_order_relaxed);
	fddActive[0].store(false, std::memory_order_relaxed);
	fddActive[1].store(false, std::memory_order_relaxed);
	fddActiveHoldFrames[0] = 0;
	fddActiveHoldFrames[1] = 0;
	hddActive.store(false, std::memory_order_relaxed);
	hddActiveHoldFrames = 0;
}

void AndroidOsd::QueueKey(int scancode, bool pressed)
{
	if (scancode < 0 || scancode >= kMaxScancode)
		return;
	std::lock_guard<std::mutex> lock(inputMutex);
	const bool wasPressed = (pendingKeys[scancode] != 0);
	pendingKeys[scancode] = pressed ? 1 : 0;
	if (pressed && !wasPressed)
		keyMinHoldFrames[scancode] = 3; // Guarantee >=3 frames (~50ms) on 0->1 edge so fast taps are never dropped
}

void AndroidOsd::SyncAllKeys(const uint8_t merged[kMaxScancode])
{
	std::lock_guard<std::mutex> lock(inputMutex);
	for (int sc = 0; sc < kMaxScancode; ++sc)
	{
		const bool pressed = (merged[sc] != 0);
		const bool wasPressed = (pendingKeys[sc] != 0);
		pendingKeys[sc] = pressed ? 1 : 0;
		if (pressed && !wasPressed)
			keyMinHoldFrames[sc] = 3;
	}
}

void AndroidOsd::ClearKeys()
{
	std::lock_guard<std::mutex> lock(inputMutex);
	pendingKeys.fill(0);
	keyMinHoldFrames.fill(0);
}

void AndroidOsd::SetPadMask(int mask)
{
	std::lock_guard<std::mutex> lock(inputMutex);
	pendingPadMask = mask;
}

void AndroidOsd::SetJoypadType(int type)
{
	joypadType.store(type, std::memory_order_relaxed);
	if (type != 2)
	{
		std::lock_guard<std::mutex> lock(inputMutex);
		pendingCyberX = 0x80;
		pendingCyberY = 0x80;
		pendingCyberThrottle = 0x80;
		pendingCyberButtons = 0;
	}
}

void AndroidOsd::SetCyberStickState(int stickX, int stickY, int throttle, int buttons)
{
	std::lock_guard<std::mutex> lock(inputMutex);
	pendingCyberX = static_cast<uint8_t>(std::clamp(stickX, 0, 255));
	pendingCyberY = static_cast<uint8_t>(std::clamp(stickY, 0, 255));
	pendingCyberThrottle = static_cast<uint8_t>(std::clamp(throttle, 0, 255));
	pendingCyberButtons = static_cast<uint16_t>(buttons & 0x03ff);
}

void AndroidOsd::SetMouseEnabled(bool enabled)
{
	std::lock_guard<std::mutex> lock(inputMutex);
	pendingMouseEnabled = enabled;
}

void AndroidOsd::AddMouseDelta(int dx, int dy)
{
	std::lock_guard<std::mutex> lock(inputMutex);
	pendingMouseDx += dx;
	pendingMouseDy += dy;
}

void AndroidOsd::SetMouseButtons(int btnMask)
{
	std::lock_guard<std::mutex> lock(inputMutex);
	const int rising = btnMask & ~pendingMouseButtons;
	pendingMouseButtons = btnMask;
	if (rising & 1)
		mouseBtnMinHoldFrames[0] = 4; // Guarantee >=4 frames (~67ms) so fast touchpad taps are never missed between MSCTRL polls
	if (rising & 2)
		mouseBtnMinHoldFrames[1] = 4;
}

void AndroidOsd::QueueFddMount(int drive, const std::string& path, bool readOnly)
{
	if (drive < 0 || drive >= 4)
		return;
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingFddOps.push_back(PendingFddOp{ drive, true, readOnly, path, nullptr });
}

std::future<bool> AndroidOsd::QueueFddMountWithFuture(int drive, const std::string& path, bool readOnly)
{
	auto prom = std::make_shared<std::promise<bool>>();
	auto fut = prom->get_future();
	if (drive < 0 || drive >= 4 || !m_machine)
	{
		prom->set_value(false);
		return fut;
	}
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingFddOps.push_back(PendingFddOp{ drive, true, readOnly, path, std::move(prom) });
	return fut;
}

void AndroidOsd::QueueFddUnmount(int drive)
{
	if (drive < 0 || drive >= 4)
		return;
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingFddOps.push_back(PendingFddOp{ drive, false, false, {}, nullptr });
}

void AndroidOsd::SyncFddState()
{
	if (!m_machine)
		return;
	for (int d = 0; d < 4; ++d)
	{
		std::string tag = "upd72065:" + std::to_string(d);
		auto* conn = dynamic_cast<floppy_connector*>(m_machine->root_device().subdevice(tag.c_str()));
		floppy_image_device* fdd = conn ? conn->get_device() : nullptr;
		bool mounted = (fdd && fdd->exists());
		fddMounted[d].store(mounted, std::memory_order_relaxed);
		if (d < 2)
		{
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "SyncFddState: FDD %d mounted=%d file='%s'",
				d, mounted ? 1 : 0, (mounted && fdd->filename()) ? fdd->filename() : "");
		}
	}
}

void AndroidOsd::QueueHddMount(int slot, const std::string& path)
{
	if (slot < 0 || slot >= 2)
		return;
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingHddOps.push_back(PendingHddOp{ slot, true, path, nullptr });
}

std::future<bool> AndroidOsd::QueueHddMountWithFuture(int slot, const std::string& path)
{
	auto prom = std::make_shared<std::promise<bool>>();
	auto fut = prom->get_future();
	if (slot < 0 || slot >= 2 || !m_machine)
	{
		prom->set_value(false);
		return fut;
	}
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingHddOps.push_back(PendingHddOp{ slot, true, path, std::move(prom) });
	return fut;
}

void AndroidOsd::QueueHddUnmount(int slot)
{
	if (slot < 0 || slot >= 2)
		return;
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingHddOps.push_back(PendingHddOp{ slot, false, {}, nullptr });
}

void AndroidOsd::SyncHddState()
{
	if (!m_machine)
		return;
	for (int s = 0; s < 2; ++s)
	{
		const char* sasiTag = (s == 0) ? "x68k_hdc" : "x68k_hdc1";
		const char* scsiTag = (s == 0) ? "exp1:cz6bs1:scsi:0:harddisk:image" : "exp1:cz6bs1:scsi:1:harddisk:image";
		auto* hdc = dynamic_cast<x68k_hdc_image_device*>(m_machine->root_device().subdevice(sasiTag));
		auto* scsiHd = dynamic_cast<harddisk_image_device*>(m_machine->root_device().subdevice(scsiTag));
		const bool sasiMounted = (hdc && hdc->exists());
		const bool scsiMounted = (scsiHd && scsiHd->exists());
		const bool mounted = sasiMounted || scsiMounted;
		hddMounted[s].store(mounted, std::memory_order_relaxed);
		if (mounted)
		{
			const char* fname = sasiMounted
				? (hdc->filename() ? hdc->filename() : "")
				: (scsiHd->filename() ? scsiHd->filename() : "");
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "SyncHddState: HDD %d mounted=1 (%s) file='%s'",
				s, sasiMounted ? "SASI" : "SCSI", fname);
		}
	}
}

void AndroidOsd::SetSpeedMode(int mode)
{
	speedMode.store(mode, std::memory_order_relaxed);
	speedModeDirty.store(true, std::memory_order_release);
	if (mode == 2) // SKIP_MAX
	{
		m_sound.Mute(true);
		m_sound.ClearBuffer();
	}
	else
	{
		m_sound.Mute(paused.load(std::memory_order_relaxed));
	}
}

void AndroidOsd::SetCpuClockMhz(int mhz)
{
	cpuClockMhz.store(std::clamp(mhz, 10, 33), std::memory_order_relaxed);
	cpuClockDirty.store(true, std::memory_order_release);
}

void AndroidOsd::SetUdFontConfig(bool enabled, const std::string& path)
{
	std::lock_guard<std::mutex> lock(udFontMutex);
	pendingUdFontEnabled = enabled;
	pendingUdFontPath = path;
	udFontDirty.store(true, std::memory_order_release);
}

void AndroidOsd::SetPaused(bool p)
{
	paused.store(p, std::memory_order_relaxed);
	pauseDirty.store(true, std::memory_order_release);
	m_sound.Mute(p || speedMode.load(std::memory_order_relaxed) == 2);
	if (p)
		m_sound.ClearBuffer();
}

void AndroidOsd::RequestSoftReset()
{
	paused.store(false, std::memory_order_relaxed);
	pauseDirty.store(true, std::memory_order_release);
	softResetPending.store(true, std::memory_order_release);
}

bool AndroidOsd::IsFddMounted(int drive) const
{
	if (drive < 0 || drive >= 4)
		return false;
	return fddMounted[drive].load(std::memory_order_relaxed);
}

bool AndroidOsd::IsFddActive(int drive) const
{
	if (drive < 0 || drive >= 2)
		return false;
	return fddMounted[drive].load(std::memory_order_relaxed) &&
	       (fddActive[drive].load(std::memory_order_relaxed) || fddActiveHoldFrames[drive] > 0);
}

bool AndroidOsd::IsHddSlotMounted(int slot) const
{
	if (slot < 0 || slot >= 2)
		return false;
	return hddMounted[slot].load(std::memory_order_relaxed);
}

bool AndroidOsd::IsHddMounted() const
{
	return hddMounted[0].load(std::memory_order_relaxed) || hddMounted[1].load(std::memory_order_relaxed);
}

bool AndroidOsd::IsHddActive() const
{
	return IsHddMounted() && hddActive.load(std::memory_order_relaxed);
}

void AndroidOsd::init(running_machine& machine)
{
	m_machine = &machine;
	__android_log_print(ANDROID_LOG_INFO, LOG_TAG, "AndroidOsd::init for system %s", machine.system().name);

	m_target = machine.render().target_alloc(nullptr, RENDER_CREATE_NO_ART);
	if (m_target)
	{
		m_target->set_bounds(768, 512);
		m_target->set_max_texture_size(2048, 2048);
		m_target->set_view(0);
	}

	RegisterInputDevices(machine);
	machine.output().add_global_notifier(AndroidOsd::OutputNotifier, this);
	machine.add_notifier(MACHINE_NOTIFY_EXIT, machine_notify_delegate(&AndroidOsd::detach_machine, this));
}

void AndroidOsd::RegisterInputDevices(running_machine& machine)
{
	auto& input = machine.input();

	if (input.class_enabled(DEVICE_CLASS_KEYBOARD))
	{
		osd::input_device& kbd = input.add_device(DEVICE_CLASS_KEYBOARD, "X68K Virtual Keyboard", "x68k_kbd", this);
		for (const auto& entry : kX68kKeyMap)
		{
			kbd.add_item(
				entry.name,
				"",
				entry.itemId,
				&AndroidOsd::GetKeyState,
				reinterpret_cast<void*>(static_cast<uintptr_t>(entry.scancode)));
		}
	}

	if (input.class_enabled(DEVICE_CLASS_MOUSE))
	{
		osd::input_device& mouse = input.add_device(DEVICE_CLASS_MOUSE, "X68K Virtual Mouse", "x68k_mouse", this);
		mouse.add_item("X", "", ITEM_ID_XAXIS, &AndroidOsd::GetMouseAxisState, reinterpret_cast<void*>(0));
		mouse.add_item("Y", "", ITEM_ID_YAXIS, &AndroidOsd::GetMouseAxisState, reinterpret_cast<void*>(1));
		mouse.add_item("Btn1", "", ITEM_ID_BUTTON1, &AndroidOsd::GetMouseButtonState, reinterpret_cast<void*>(0));
		mouse.add_item("Btn2", "", ITEM_ID_BUTTON2, &AndroidOsd::GetMouseButtonState, reinterpret_cast<void*>(1));
	}

	if (input.class_enabled(DEVICE_CLASS_JOYSTICK))
	{
		osd::input_device& joy = input.add_device(DEVICE_CLASS_JOYSTICK, "X68K Virtual Joypad", "x68k_joy0", this);
		joy.add_item("X", "", ITEM_ID_XAXIS, &AndroidOsd::GetJoyAxisState, reinterpret_cast<void*>(0));
		joy.add_item("Y", "", ITEM_ID_YAXIS, &AndroidOsd::GetJoyAxisState, reinterpret_cast<void*>(1));
		joy.add_item("HatUp", "", ITEM_ID_HAT1UP, &AndroidOsd::GetJoyHatState, reinterpret_cast<void*>(0));
		joy.add_item("HatDown", "", ITEM_ID_HAT1DOWN, &AndroidOsd::GetJoyHatState, reinterpret_cast<void*>(1));
		joy.add_item("HatLeft", "", ITEM_ID_HAT1LEFT, &AndroidOsd::GetJoyHatState, reinterpret_cast<void*>(2));
		joy.add_item("HatRight", "", ITEM_ID_HAT1RIGHT, &AndroidOsd::GetJoyHatState, reinterpret_cast<void*>(3));
		joy.add_item("B1", "", ITEM_ID_BUTTON1, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(0));
		joy.add_item("B2", "", ITEM_ID_BUTTON2, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(1));
		joy.add_item("B3", "", ITEM_ID_BUTTON3, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(2));
		joy.add_item("B4", "", ITEM_ID_BUTTON4, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(3));
		joy.add_item("B5", "", ITEM_ID_BUTTON5, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(4));
		joy.add_item("B6", "", ITEM_ID_BUTTON6, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(5));
		joy.add_item("Start", "", ITEM_ID_START, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(6));
		joy.add_item("Select", "", ITEM_ID_SELECT, &AndroidOsd::GetJoyButtonState, reinterpret_cast<void*>(7));
	}
}

s32 AndroidOsd::GetKeyState(void* device_internal, void* item_internal)
{
	auto* self = static_cast<AndroidOsd*>(device_internal);
	int sc = static_cast<int>(reinterpret_cast<uintptr_t>(item_internal));
	if (!self || sc < 0 || sc >= kMaxScancode)
		return 0;
	return self->keyState[sc];
}

s32 AndroidOsd::GetMouseAxisState(void* device_internal, void* item_internal)
{
	auto* self = static_cast<AndroidOsd*>(device_internal);
	if (!self)
		return 0;
	uintptr_t axis = reinterpret_cast<uintptr_t>(item_internal);
	return (axis == 0) ? self->mouseDeltaX : self->mouseDeltaY;
}

s32 AndroidOsd::GetMouseButtonState(void* device_internal, void* item_internal)
{
	auto* self = static_cast<AndroidOsd*>(device_internal);
	if (!self)
		return 0;
	uintptr_t btn = reinterpret_cast<uintptr_t>(item_internal);
	return (self->mouseButtons & (1 << btn)) ? 1 : 0;
}

s32 AndroidOsd::GetJoyAxisState(void* device_internal, void* item_internal)
{
	auto* self = static_cast<AndroidOsd*>(device_internal);
	if (!self)
		return 0;
	uintptr_t axis = reinterpret_cast<uintptr_t>(item_internal);
	return (axis == 0) ? self->joyAxisX : self->joyAxisY;
}

s32 AndroidOsd::GetJoyHatState(void* device_internal, void* item_internal)
{
	auto* self = static_cast<AndroidOsd*>(device_internal);
	if (!self)
		return 0;
	uintptr_t dir = reinterpret_cast<uintptr_t>(item_internal);
	return (self->joyHatMask & (1 << dir)) ? 1 : 0;
}

s32 AndroidOsd::GetJoyButtonState(void* device_internal, void* item_internal)
{
	auto* self = static_cast<AndroidOsd*>(device_internal);
	if (!self)
		return 0;
	uintptr_t btn = reinterpret_cast<uintptr_t>(item_internal);
	return (self->joyButtons & (1 << btn)) ? 1 : 0;
}

void AndroidOsd::OutputNotifier(void* param, osd::output_item const& item, s32, s64)
{
	auto* self = static_cast<AndroidOsd*>(param);
	if (!self)
		return;
	std::string_view name = item.name();
	if (name == "key_led_caps")
	{
		// X68000 keyboard LED output is active-low (0 = lit, 1 = off)
		self->capsLed.store(item.value() == 0, std::memory_order_relaxed);
	}
	else if (name == "key_led_kana")
	{
		self->kanaLed.store(item.value() == 0, std::memory_order_relaxed);
	}
	else if (name == "access_drv0")
	{
		// X68000 FDD access LED output is active-low (0 = lit, 1 = off)
		self->fddActive[0].store(item.value() == 0, std::memory_order_relaxed);
	}
	else if (name == "access_drv1")
	{
		self->fddActive[1].store(item.value() == 0, std::memory_order_relaxed);
	}
}

void AndroidOsd::ProcessPendingFddOps()
{
	if (!m_machine)
		return;

	std::vector<PendingFddOp> ops;
	{
		std::lock_guard<std::mutex> lock(fddMutex);
		if (pendingFddOps.empty())
			return;
		ops.swap(pendingFddOps);
	}

	for (const auto& op : ops)
	{
		bool ok = false;
		std::string tag = "upd72065:" + std::to_string(op.drive);
		auto* conn = dynamic_cast<floppy_connector*>(m_machine->root_device().subdevice(tag.c_str()));
		if (!conn)
		{
			__android_log_print(ANDROID_LOG_WARN, LOG_TAG, "FDD connector not found: %s", tag.c_str());
			if (op.done) op.done->set_value(false);
			continue;
		}
		floppy_image_device* fdd = conn->get_device();
		if (!fdd)
		{
			__android_log_print(ANDROID_LOG_WARN, LOG_TAG, "FDD device null for: %s", tag.c_str());
			if (op.done) op.done->set_value(false);
			continue;
		}
		if (op.mount)
		{
			auto err = fdd->load(op.path);
			ok = !err.first && fdd->exists();
			if (ok)
			{
				fddMounted[op.drive].store(true, std::memory_order_relaxed);
				__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "FDD %d mount OK: exists=%d path='%s'",
					op.drive, fdd->exists() ? 1 : 0, op.path.c_str());
			}
			else
			{
				fddMounted[op.drive].store(fdd->exists(), std::memory_order_relaxed);
				__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "FDD %d mount FAIL: exists=%d path='%s' err='%s'",
					op.drive, fdd->exists() ? 1 : 0, op.path.c_str(), err.second.c_str());
			}
		}
		else
		{
			fdd->unload();
			fddMounted[op.drive].store(false, std::memory_order_relaxed);
			ok = true;
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "FDD %d unmounted", op.drive);
		}
		if (op.done)
			op.done->set_value(ok);
	}
}

void AndroidOsd::ProcessPendingHddOps()
{
	if (!m_machine)
		return;

	std::vector<PendingHddOp> ops;
	{
		std::lock_guard<std::mutex> lock(fddMutex);
		if (pendingHddOps.empty())
			return;
		ops.swap(pendingHddOps);
	}

	for (const auto& op : ops)
	{
		bool ok = false;
		const char* scsiTag = (op.slot == 0) ? "exp1:cz6bs1:scsi:0:harddisk:image" : "exp1:cz6bs1:scsi:1:harddisk:image";
		auto* scsiHd = dynamic_cast<harddisk_image_device*>(m_machine->root_device().subdevice(scsiTag));
		const char* sasiTag = (op.slot == 0) ? "x68k_hdc" : "x68k_hdc1";
		auto* hdc = dynamic_cast<x68k_hdc_image_device*>(m_machine->root_device().subdevice(sasiTag));
		device_image_interface* targetImg = scsiHd ? static_cast<device_image_interface*>(scsiHd)
		                                           : static_cast<device_image_interface*>(hdc);
		if (!targetImg)
		{
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "HDD device not found: %s", sasiTag);
			if (op.done) op.done->set_value(false);
			continue;
		}
		if (op.mount)
		{
			auto err = targetImg->load(op.path);
			ok = !err.first && targetImg->exists();
			hddMounted[op.slot].store(ok, std::memory_order_relaxed);
			if (ok)
			{
				__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "HDD %d mount OK (%s): path='%s'",
					op.slot, scsiHd ? "SCSI" : "SASI", op.path.c_str());
				// Auto-reset ONLY on interactive UI mount (op.done != nullptr) when FDD 0 & 1 are empty (never on boot restore!)
				if (op.done != nullptr &&
				    op.slot == 0 &&
				    !fddMounted[0].load(std::memory_order_relaxed) &&
				    !fddMounted[1].load(std::memory_order_relaxed))
				{
					softResetPending.store(true, std::memory_order_release);
				}
			}
			else
			{
				__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "HDD %d mount FAIL: path='%s' err='%s'",
					op.slot, op.path.c_str(), err.second.c_str());
			}
		}
		else
		{
			targetImg->unload();
			hddMounted[op.slot].store(false, std::memory_order_relaxed);
			ok = true;
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "HDD %d unmounted", op.slot);
		}
		if (op.done)
			op.done->set_value(ok);
	}
}

std::future<bool> AndroidOsd::QueueSaveStateWithFuture(const std::string& path)
{
	auto prom = std::make_shared<std::promise<bool>>();
	auto fut = prom->get_future();
	if (!m_machine || !coreBooted.load(std::memory_order_relaxed) || path.empty())
	{
		prom->set_value(false);
		return fut;
	}
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingSaveOps.push_back(PendingSaveOp{ false, path, std::move(prom) });
	return fut;
}

std::future<bool> AndroidOsd::QueueLoadStateWithFuture(const std::string& path)
{
	auto prom = std::make_shared<std::promise<bool>>();
	auto fut = prom->get_future();
	if (!m_machine || !coreBooted.load(std::memory_order_relaxed) || path.empty())
	{
		prom->set_value(false);
		return fut;
	}
	std::lock_guard<std::mutex> lock(fddMutex);
	pendingSaveOps.push_back(PendingSaveOp{ true, path, std::move(prom) });
	return fut;
}

void AndroidOsd::ProcessPendingSaveOps()
{
	if (!m_machine)
		return;

	std::vector<PendingSaveOp> ops;
	{
		std::lock_guard<std::mutex> lock(fddMutex);
		if (pendingSaveOps.empty())
			return;
		ops.swap(pendingSaveOps);
	}

	// Only schedule the last op synchronously; resolve earlier superseded ones with false
	for (size_t i = 0; i + 1 < ops.size(); ++i)
	{
		if (ops[i].done)
			ops[i].done->set_value(false);
	}
	PendingSaveOp& op = ops.back();
	if (!coreBooted.load(std::memory_order_relaxed))
	{
		if (op.done)
			op.done->set_value(false);
		return;
	}
	auto done = op.done;
	const bool isLoad = op.isLoad;
	std::string pathCopy = op.path;
	if (isLoad)
	{
		m_machine->schedule_load_with_callback(std::move(pathCopy), [this, done](bool ok) {
			if (ok)
			{
				m_sound.ClearBuffer();
				paceInit = false;
				speedInit = false;
				ffCarryValid = false;
			}
			if (done)
				done->set_value(ok);
		});
	}
	else
	{
		m_machine->schedule_save_with_callback(std::move(pathCopy), [done](bool ok) {
			if (done)
				done->set_value(ok);
		});
	}
}

void AndroidOsd::CaptureFrame()
{
	if (!m_target)
		return;

	render_primitive_list& primlist = m_target->get_primitives();
	primlist.acquire_lock();

	const render_primitive* best = nullptr;
	float bestArea = 0.0f;

	for (const render_primitive& prim : primlist)
	{
		if (prim.type != render_primitive::QUAD || prim.texture.base == nullptr)
			continue;
		if (!PRIMFLAG_GET_SCREENTEX(prim.flags))
			continue;
		uint32_t fmt = PRIMFLAG_GET_TEXFORMAT(prim.flags);
		if (fmt != TEXFORMAT_RGB32)
			continue;
		if (prim.texture.width == 0 || prim.texture.height == 0)
			continue;
		float area = static_cast<float>(prim.texture.width) * static_cast<float>(prim.texture.height);
		if (area > bestArea)
		{
			bestArea = area;
			best = &prim;
		}
	}

	if (best)
	{
		m_draw.SubmitFrameRgb32(
			static_cast<const uint32_t*>(best->texture.base),
			static_cast<int>(best->texture.width),
			static_cast<int>(best->texture.height),
			static_cast<size_t>(best->texture.rowpixels),
			best->color.r,
			best->color.g,
			best->color.b);
	}

	primlist.release_lock();
}

void AndroidOsd::update(bool skip_redraw)
{
	ProcessPendingFddOps();
	ProcessPendingHddOps();
	ProcessPendingSaveOps();

	if (m_machine)
	{
		for (int d = 0; d < 2; ++d)
		{
			if (fddActive[d].load(std::memory_order_relaxed))
				fddActiveHoldFrames[d] = 6;
			else if (fddActiveHoldFrames[d] > 0)
				--fddActiveHoldFrames[d];
		}
		bool anyHddAct = false;
		if (auto* hdc0 = dynamic_cast<x68k_hdc_image_device*>(m_machine->root_device().subdevice("x68k_hdc")))
			anyHddAct = hdc0->consume_activity() || anyHddAct;
		if (auto* hdc1 = dynamic_cast<x68k_hdc_image_device*>(m_machine->root_device().subdevice("x68k_hdc1")))
			anyHddAct = hdc1->consume_activity() || anyHddAct;
		if (auto* scsiExt = dynamic_cast<x68k_scsiext_device*>(m_machine->root_device().subdevice("exp1:cz6bs1")))
			anyHddAct = scsiExt->consume_activity() || anyHddAct;
		if (anyHddAct)
			hddActiveHoldFrames = 8;
		if (hddActiveHoldFrames > 0)
		{
			--hddActiveHoldFrames;
			hddActive.store(true, std::memory_order_relaxed);
		}
		else
		{
			hddActive.store(false, std::memory_order_relaxed);
		}
		if (pauseDirty.exchange(false, std::memory_order_acq_rel))
		{
			if (paused.load(std::memory_order_relaxed))
				m_machine->pause();
			else
				m_machine->resume();
		}
		if (softResetPending.exchange(false, std::memory_order_acq_rel))
		{
			m_machine->resume();
			m_machine->schedule_hard_reset();
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "Hard reset executed on emu thread");
		}
		if (cpuClockDirty.exchange(false, std::memory_order_acq_rel))
		{
			const int mhz = std::clamp(cpuClockMhz.load(std::memory_order_relaxed), 10, 33);
			if (device_t* cpu = m_machine->root_device().subdevice("maincpu"))
			{
				cpu->set_unscaled_clock(static_cast<u32>(mhz) * 1'000'000U);
				__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "CPU clock set to %d MHz", mhz);
			}
		}
		if (udFontDirty.exchange(false, std::memory_order_acq_rel))
		{
			bool en = false;
			std::string path;
			{
				std::lock_guard<std::mutex> lock(udFontMutex);
				en = pendingUdFontEnabled;
				path = pendingUdFontPath;
			}
			if (auto* x68k = dynamic_cast<x68k_state*>(&m_machine->root_device()))
			{
				x68k->set_ud_font(en, path);
			}
		}
		if (speedModeDirty.exchange(false, std::memory_order_acq_rel))
		{
			int mode = speedMode.load(std::memory_order_relaxed);
			auto& vid = m_machine->video();
			ffCarryValid = false;
			ocDynamicSkip = 0;
			speedInit = false;
			const double sndScale = (mode == 1) ? 0.5 : 1.0;
			if (device_t* ym = m_machine->root_device().subdevice("ym2151"))
				ym->set_clock_scale(sndScale);
			if (device_t* oki = m_machine->root_device().subdevice("okim6258"))
				oki->set_clock_scale(sndScale);

			if (mode == 2) // SKIP_MAX
			{
				vid.set_fastforward(true);
				vid.set_throttled(false);
				vid.set_speed_factor(1000);
			}
			else if (mode == 1) // FF_2X_BGM (exact 2.0x speed locked by 1x AAudio + 2:1 OSD decimation + 0.5x sound-chip clock)
			{
				vid.set_fastforward(false);
				vid.set_throttled(true);
				vid.set_speed_factor(1000); // Keep MAME sound_manager at 1:1 (prevent double 2:1 decimation!)
				vid.set_frameskip(8);       // Render 4/12 frames (~38 visual fps at 2.0x) for ample CPU headroom
			}
			else // NORMAL (zero frameskip at 10-16MHz to prevent translucency flicker)
			{
				vid.set_fastforward(false);
				vid.set_throttled(true);
				vid.set_speed_factor(1000);
				vid.set_frameskip(0);
			}
		}
		// Gentle dynamic frameskip protection ONLY when overclocked (>16 MHz) in NORMAL mode
		if (speedMode.load(std::memory_order_relaxed) == 0 && cpuClockMhz.load(std::memory_order_relaxed) > 16)
		{
			const int64_t ocNowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
			if ((ocNowNs - lastOcCheckNs) >= 500'000'000LL)
			{
				lastOcCheckNs = ocNowNs;
				int desired = 0;
				if (smoothedSpeedPct < 75.0)
					desired = 2;
				else if (smoothedSpeedPct < 90.0)
					desired = 1;
				else if (ocDynamicSkip > 0 && perfTotalFrames > 0 && (perfAccumEmuUs / std::max(1, perfTotalFrames)) < 12000)
					desired = ocDynamicSkip - 1;
				if (desired != ocDynamicSkip)
				{
					ocDynamicSkip = desired;
					m_machine->video().set_frameskip(ocDynamicSkip);
				}
			}
		}
		m_sound.MaybeLogDiagnostics(actualSpeedX100.load(std::memory_order_relaxed));
	}

	if (!skip_redraw)
	{
		const auto t0 = std::chrono::steady_clock::now();
		CaptureFrame();
		const auto t1 = std::chrono::steady_clock::now();
		const int64_t blitUs = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
		lastBlitUs = blitUs;
		perfAccumBlitUs += blitUs;
		++perfRenderedFrames;
	}
	else
	{
		lastBlitUs = 0;
	}
	++perfTotalFrames;

	if (m_machine)
	{
		const int64_t nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
		if (lastPerfLogNs == 0)
			lastPerfLogNs = nowNs;
		else if ((nowNs - lastPerfLogNs) >= 5'000'000'000LL)
		{
			const double elapsedSec = static_cast<double>(nowNs - lastPerfLogNs) * 1e-9;
			const int frames = std::max(1, perfTotalFrames);
			const int avgEmuUs = static_cast<int>(perfAccumEmuUs / frames);
			const int avgBlitUs = static_cast<int>(perfAccumBlitUs / std::max(1, perfRenderedFrames));
			const int avgWaitUs = static_cast<int>(perfAccumWaitUs / frames);
			const double fps = static_cast<double>(perfRenderedFrames) / elapsedSec;
			const screen_device* scr = screen_device_enumerator(m_machine->root_device()).first();
			const double crtcHz = (scr && scr->frame_period().as_double() > 0.0)
				? (1.0 / scr->frame_period().as_double())
				: 0.0;
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag",
				"PerfDiag: clk=%dMHz mode=%d speed=%d%% emu_us=%d blit_us=%d wait_us=%d skip=%d fps=%.1f hz=%.1f",
				cpuClockMhz.load(std::memory_order_relaxed),
				speedMode.load(std::memory_order_relaxed),
				actualSpeedX100.load(std::memory_order_relaxed),
				avgEmuUs, avgBlitUs, avgWaitUs,
				m_machine->video().effective_frameskip(),
				fps, crtcHz);
			lastPerfLogNs = nowNs;
			perfAccumEmuUs = 0;
			perfAccumBlitUs = 0;
			perfAccumWaitUs = 0;
			perfTotalFrames = 0;
			perfRenderedFrames = 0;
		}
	}
}

bool AndroidOsd::pace_frame(double emu_time_sec, int speed_factor, bool is_paused)
{
	using clock = std::chrono::steady_clock;
	const auto now = clock::now();
	const int64_t nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();

	if (lastPaceExitNs > 0)
	{
		const int64_t frameWorkUs = (nowNs - lastPaceExitNs) / 1000;
		perfAccumEmuUs += std::max<int64_t>(0, frameWorkUs - lastBlitUs);
	}

	if (is_paused || paused.load(std::memory_order_relaxed))
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
		paceInit = false;
		speedInit = false;
		lastPaceExitNs = 0;
		return true;
	}

	// Update true wall-clock speed over >=250ms windows (including wait_us and SKIP_MAX).
	auto update_speed = [&](double emuSec, int64_t wallNs) {
		if (!speedInit)
		{
			lastSpeedEmuSec = emuSec;
			lastSpeedWallNs = wallNs;
			speedInit = true;
			return;
		}
		const double dEmu = emuSec - lastSpeedEmuSec;
		const double dWall = static_cast<double>(wallNs - lastSpeedWallNs) * 1e-9;
		if (dWall >= 0.25)
		{
			if (dEmu > 0.0)
			{
				const double pct = (dEmu / dWall) * 100.0;
				smoothedSpeedPct = smoothedSpeedPct * 0.50 + pct * 0.50;
				actualSpeedX100.store(std::clamp(static_cast<int>(smoothedSpeedPct + 0.5), 0, 9999), std::memory_order_relaxed);
			}
			lastSpeedEmuSec = emuSec;
			lastSpeedWallNs = wallNs;
		}
	};

	const int mode = speedMode.load(std::memory_order_relaxed);
	if (mode == 2) // SKIP_MAX
	{
		update_speed(emu_time_sec, nowNs);
		paceInit = false;
		lastPaceExitNs = nowNs;
		return true;
	}

	// Track whether AAudio callback is alive (fall back cleanly if stalled >100ms).
	const uint64_t cbCount = m_sound.GetCallbackCount();
	if (cbCount != lastSeenAudioCb)
	{
		lastSeenAudioCb = cbCount;
		lastAudioCbAdvanceNs = nowNs;
	}
	const bool audioAlive = m_sound.IsActivelyDraining() && ((nowNs - lastAudioCbAdvanceNs) < 100'000'000LL);

	if ((mode == 0 || mode == 1) && audioAlive)
	{
		// Audio-driven pacing:
		//   mode 0 (NORMAL): 1x audio locks speed cleanly to 100%.
		//   mode 1 (FF_2X_BGM): 0.5x sound-chip clock + audio pacing locks speed to 200% with 1.0x pitch/tempo BGM.
		const int target = m_sound.GetTargetFrames();
		const auto deadline = now + std::chrono::milliseconds(25);
		const auto waitStart = now;
		while (m_sound.GetBufferedFrames() > target)
		{
			if (speedModeDirty.load(std::memory_order_relaxed) ||
			    pauseDirty.load(std::memory_order_relaxed) ||
			    softResetPending.load(std::memory_order_relaxed) ||
			    !m_sound.IsActivelyDraining())
				break;
			if (clock::now() >= deadline)
				break;
			std::this_thread::sleep_for(std::chrono::microseconds(500));
		}
		const auto endNow = clock::now();
		perfAccumWaitUs += std::chrono::duration_cast<std::chrono::microseconds>(endNow - waitStart).count();
		lastPaceEmuSec = emu_time_sec;
		lastPaceWallNs = std::chrono::duration_cast<std::chrono::nanoseconds>(endNow.time_since_epoch()).count();
		lastPaceExitNs = lastPaceWallNs;
		update_speed(emu_time_sec, lastPaceExitNs);
		paceInit = true;
		return true;
	}

	// Debt-free wall-clock pacing for muted/audio-inactive fallback.
	if (!paceInit)
	{
		lastPaceEmuSec = emu_time_sec;
		lastPaceWallNs = nowNs;
		lastPaceExitNs = nowNs;
		update_speed(emu_time_sec, nowNs);
		paceInit = true;
		return true;
	}

	const double dEmu = std::clamp(emu_time_sec - lastPaceEmuSec, 0.001, 0.05);
	const double sf = (mode == 1) ? 2.0 : ((speed_factor > 0) ? (static_cast<double>(speed_factor) * 0.001) : 1.0);
	const int64_t targetDeltaNs = static_cast<int64_t>((dEmu / sf) * 1e9);
	const int64_t elapsedNs = nowNs - lastPaceWallNs;
	if (elapsedNs < targetDeltaNs)
	{
		const int64_t sleepNs = targetDeltaNs - elapsedNs;
		std::this_thread::sleep_for(std::chrono::nanoseconds(sleepNs));
		perfAccumWaitUs += sleepNs / 1000;
	}
	lastPaceEmuSec = emu_time_sec;
	lastPaceWallNs = std::chrono::duration_cast<std::chrono::nanoseconds>(clock::now().time_since_epoch()).count();
	lastPaceExitNs = lastPaceWallNs;
	update_speed(emu_time_sec, lastPaceExitNs);
	return true;
}

void AndroidOsd::input_update(bool relative_reset)
{
	std::lock_guard<std::mutex> lock(inputMutex);

	for (int i = 0; i < kMaxScancode; ++i)
	{
		const bool held = (pendingKeys[i] != 0) || (keyMinHoldFrames[i] > 0);
		keyState[i] = held ? 1 : 0;
		if (relative_reset && pendingKeys[i] == 0 && keyMinHoldFrames[i] > 0)
			--keyMinHoldFrames[i];
	}

	if (relative_reset)
	{
		mouseDeltaX = pendingMouseDx * osd::input_device::RELATIVE_PER_PIXEL;
		mouseDeltaY = pendingMouseDy * osd::input_device::RELATIVE_PER_PIXEL;
		pendingMouseDx = 0;
		pendingMouseDy = 0;
	}
	int mb = pendingMouseButtons;
	for (int b = 0; b < 2; ++b)
	{
		if (mouseBtnMinHoldFrames[b] > 0)
		{
			mb |= (1 << b);
			if (relative_reset && !(pendingMouseButtons & (1 << b)))
				--mouseBtnMinHoldFrames[b];
		}
	}
	mouseButtons = mb;

	int x = 0;
	int y = 0;
	int hat = 0;
	if (pendingPadMask & (1 << RPAD_UP))    { y -= osd::input_device::ABSOLUTE_MAX; hat |= (1 << 0); }
	if (pendingPadMask & (1 << RPAD_DOWN))  { y += osd::input_device::ABSOLUTE_MAX; hat |= (1 << 1); }
	if (pendingPadMask & (1 << RPAD_LEFT))  { x -= osd::input_device::ABSOLUTE_MAX; hat |= (1 << 2); }
	if (pendingPadMask & (1 << RPAD_RIGHT)) { x += osd::input_device::ABSOLUTE_MAX; hat |= (1 << 3); }
	joyAxisX = x;
	joyAxisY = y;
	joyHatMask = hat;

	int jb = 0;
	const int padType = joypadType.load(std::memory_order_relaxed);
	if (m_machine)
	{
		if (auto* x68k = dynamic_cast<x68k_state*>(&m_machine->root_device()))
		{
			const bool isCyber = (padType == 2);
			x68k->set_cyberstick_enabled(isCyber);
			if (isCyber)
				x68k->set_cyberstick_state(pendingCyberX, pendingCyberY, pendingCyberThrottle, pendingCyberButtons);
		}
	}
	if (padType == 2)
	{
		// Cyber Stick active on Port 1: keep standard digital pad neutral
		joyAxisX = 0;
		joyAxisY = 0;
		joyHatMask = 0;
		joyButtons = 0;
		return;
	}
	if (pendingPadMask & (1 << RPAD_B))      jb |= (1 << 0);
	if (pendingPadMask & (1 << RPAD_A))      jb |= (1 << 1);
	if (padType == 0)
	{
		// Standard Sharp X68000 2-button joypad mode:
		// Alias Y/X to Trigger A/B so all 4 face buttons respond, and do NOT assert FM Towns Run/Select
		// (which short LEFT+RIGHT and UP+DOWN on townspad/towns6b; EmulatorController sends RETURN/ESC instead).
		if (pendingPadMask & (1 << RPAD_Y))  jb |= (1 << 0);
		if (pendingPadMask & (1 << RPAD_X))  jb |= (1 << 1);
	}
	else
	{
		if (pendingPadMask & (1 << RPAD_Y))      jb |= (1 << 2);
		if (pendingPadMask & (1 << RPAD_X))      jb |= (1 << 3);
		if (pendingPadMask & (1 << RPAD_L))      jb |= (1 << 4);
		if (pendingPadMask & (1 << RPAD_R))      jb |= (1 << 5);
		if (pendingPadMask & (1 << RPAD_START))  jb |= (1 << 6);
		if (pendingPadMask & (1 << RPAD_SELECT)) jb |= (1 << 7);
	}
	joyButtons = jb;
}

void AndroidOsd::check_osd_inputs()
{
}

void AndroidOsd::set_verbose(bool print_verbose)
{
	m_verbose = print_verbose;
}

void AndroidOsd::init_debugger() {}
void AndroidOsd::wait_for_debugger(device_t&, bool) {}

bool AndroidOsd::no_sound() { return false; }
bool AndroidOsd::sound_external_per_channel_volume() { return false; }
bool AndroidOsd::sound_split_streams_per_source() { return false; }
uint32_t AndroidOsd::sound_get_generation()
{
	return audioGen.load(std::memory_order_relaxed);
}

osd::audio_info AndroidOsd::sound_get_information()
{
	osd::audio_info info{};
	info.m_generation = sound_get_generation();
	info.m_default_sink = 1;
	info.m_default_source = 0;

	osd::audio_info::node_info node{};
	node.m_name = "aaudio";
	node.m_display_name = "Android AAudio";
	node.m_id = 1;
	node.m_rate = { 48000, 48000, 48000 };
	node.m_port_names = { "L", "R" };
	node.m_port_positions = { osd::channel_position::FL(), osd::channel_position::FR() };
	node.m_sinks = 2;
	node.m_sources = 0;

	info.m_nodes.push_back(std::move(node));
	{
		std::lock_guard<std::mutex> lock(audioStreamMutex);
		info.m_streams = activeAudioStreams;
	}
	return info;
}

uint32_t AndroidOsd::sound_stream_sink_open(uint32_t node, std::string, uint32_t)
{
	std::lock_guard<std::mutex> lock(audioStreamMutex);
	uint32_t id = nextStreamId++;
	activeAudioStreams.emplace_back(id, node, std::vector<float>{ 0.0f, 0.0f });
	audioGen.fetch_add(1, std::memory_order_relaxed);
	return id;
}

uint32_t AndroidOsd::sound_stream_source_open(uint32_t, std::string, uint32_t)
{
	return 0;
}

void AndroidOsd::sound_stream_close(uint32_t id)
{
	std::lock_guard<std::mutex> lock(audioStreamMutex);
	auto it = std::remove_if(activeAudioStreams.begin(), activeAudioStreams.end(),
		[id](const osd::audio_info::stream_info& s) { return s.m_id == id; });
	if (it != activeAudioStreams.end())
	{
		activeAudioStreams.erase(it, activeAudioStreams.end());
		audioGen.fetch_add(1, std::memory_order_relaxed);
	}
}

void AndroidOsd::sound_stream_sink_update(uint32_t, const int16_t* buffer, int samples_this_frame)
{
	if (!buffer || samples_this_frame <= 0)
		return;
	const int mode = speedMode.load(std::memory_order_relaxed);
	if (mode == 2 || paused.load(std::memory_order_relaxed))
		return;
	if (mode == 1) // FF_2X_BGM: 2:1 stereo decimation keeps pitch normal & avoids ring overrun
	{
		const size_t maxOut = static_cast<size_t>((samples_this_frame + 1) / 2);
		if (ffAudioBuf.size() < maxOut * 2)
			ffAudioBuf.resize(maxOut * 2);
		int outFrames = 0;
		int i = 0;
		if (ffCarryValid)
		{
			ffAudioBuf[outFrames * 2]     = static_cast<int16_t>((static_cast<int32_t>(ffCarryL) + buffer[0]) >> 1);
			ffAudioBuf[outFrames * 2 + 1] = static_cast<int16_t>((static_cast<int32_t>(ffCarryR) + buffer[1]) >> 1);
			++outFrames;
			ffCarryValid = false;
			i = 1;
		}
		for (; i + 1 < samples_this_frame; i += 2)
		{
			ffAudioBuf[outFrames * 2]     = static_cast<int16_t>((static_cast<int32_t>(buffer[i * 2])     + buffer[(i + 1) * 2])     >> 1);
			ffAudioBuf[outFrames * 2 + 1] = static_cast<int16_t>((static_cast<int32_t>(buffer[i * 2 + 1]) + buffer[(i + 1) * 2 + 1]) >> 1);
			++outFrames;
		}
		if (i < samples_this_frame)
		{
			ffCarryL = buffer[i * 2];
			ffCarryR = buffer[i * 2 + 1];
			ffCarryValid = true;
		}
		if (outFrames > 0)
			m_sound.PushSamples(ffAudioBuf.data(), outFrames);
		return;
	}
	m_sound.PushSamples(buffer, samples_this_frame);
}

void AndroidOsd::sound_stream_source_update(uint32_t, int16_t* buffer, int samples_this_frame)
{
	if (buffer && samples_this_frame > 0)
		std::memset(buffer, 0, static_cast<size_t>(samples_this_frame) * 2 * sizeof(int16_t));
}

void AndroidOsd::sound_stream_set_volumes(uint32_t, const std::vector<float>&) {}
void AndroidOsd::sound_begin_update() {}
void AndroidOsd::sound_end_update() {}

void AndroidOsd::customize_input_type_list(std::vector<input_type_entry>& typelist)
{
	// MAME's core inpttype.ipp only defines KEYCODE_* defaults for IPT_JOYSTICK_* and IPT_BUTTON*,
	// leaving JOYCODE_* binding to the OSD. Bind Player 1 exclusively to our virtual joypad (index 0)
	// and clear keyboard defaults on joystick ports so X68000 keyboard typing never triggers phantom pad inputs.
	for (input_type_entry& entry : typelist)
	{
		if (entry.type() == IPT_MOUSE_X)
		{
			entry.defseq(SEQ_TYPE_STANDARD) = input_seq(MOUSECODE_X_INDEXED(0));
			entry.defseq(SEQ_TYPE_DECREMENT) = input_seq();
			entry.defseq(SEQ_TYPE_INCREMENT) = input_seq();
			continue;
		}
		if (entry.type() == IPT_MOUSE_Y)
		{
			entry.defseq(SEQ_TYPE_STANDARD) = input_seq(MOUSECODE_Y_INDEXED(0));
			entry.defseq(SEQ_TYPE_DECREMENT) = input_seq();
			entry.defseq(SEQ_TYPE_INCREMENT) = input_seq();
			continue;
		}
		if (entry.player() == 0)
		{
			switch (entry.type())
			{
			case IPT_JOYSTICK_UP:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_HAT1UP_INDEXED(0), input_seq::or_code, JOYCODE_Y_UP_SWITCH_INDEXED(0));
				break;
			case IPT_JOYSTICK_DOWN:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_HAT1DOWN_INDEXED(0), input_seq::or_code, JOYCODE_Y_DOWN_SWITCH_INDEXED(0));
				break;
			case IPT_JOYSTICK_LEFT:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_HAT1LEFT_INDEXED(0), input_seq::or_code, JOYCODE_X_LEFT_SWITCH_INDEXED(0));
				break;
			case IPT_JOYSTICK_RIGHT:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_HAT1RIGHT_INDEXED(0), input_seq::or_code, JOYCODE_X_RIGHT_SWITCH_INDEXED(0));
				break;
			case IPT_BUTTON1:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_BUTTON1_INDEXED(0));
				break;
			case IPT_BUTTON2:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_BUTTON2_INDEXED(0));
				break;
			case IPT_BUTTON3:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_BUTTON3_INDEXED(0));
				break;
			case IPT_BUTTON4:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_BUTTON4_INDEXED(0));
				break;
			case IPT_BUTTON5:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_BUTTON5_INDEXED(0));
				break;
			case IPT_BUTTON6:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_BUTTON6_INDEXED(0));
				break;
			case IPT_START:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_START_INDEXED(0));
				break;
			case IPT_SELECT:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq(JOYCODE_SELECT_INDEXED(0));
				break;
			default:
				break;
			}
		}
		else
		{
			switch (entry.type())
			{
			case IPT_JOYSTICK_UP:
			case IPT_JOYSTICK_DOWN:
			case IPT_JOYSTICK_LEFT:
			case IPT_JOYSTICK_RIGHT:
			case IPT_BUTTON1:
			case IPT_BUTTON2:
			case IPT_BUTTON3:
			case IPT_BUTTON4:
			case IPT_BUTTON5:
			case IPT_BUTTON6:
			case IPT_START:
			case IPT_SELECT:
				entry.defseq(SEQ_TYPE_STANDARD) = input_seq();
				break;
			default:
				break;
			}
		}
	}
}
void AndroidOsd::add_audio_to_recording(const int16_t*, int) {}
std::vector<ui::menu_item> AndroidOsd::get_slider_list() { return {}; }

osd_font::ptr AndroidOsd::font_alloc() { return nullptr; }
bool AndroidOsd::get_font_families(std::string const&, std::vector<std::pair<std::string, std::string>>&) { return false; }

bool AndroidOsd::execute_command(const char*) { return false; }

std::unique_ptr<osd::midi_input_port> AndroidOsd::create_midi_input(std::string_view) { return nullptr; }
std::unique_ptr<osd::midi_output_port> AndroidOsd::create_midi_output(std::string_view) { return nullptr; }
std::vector<osd::midi_port_info> AndroidOsd::list_midi_ports() { return {}; }

std::unique_ptr<osd::network_device> AndroidOsd::open_network_device(int, osd::network_handler&) { return nullptr; }
std::vector<osd::network_device_info> AndroidOsd::list_network_devices() { return {}; }
