// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#include "AndroidCore.h"
#include "AndroidOsd.h"

#include "emu.h"
#include "drivenum.h"
#include "emuopts.h"
#include "machine.h"
#include "video.h"

#include <android/log.h>
#include <sys/resource.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <future>
#include <memory>

#define LOG_TAG "X68KCleanCore"

namespace {

bool FileExists(const std::string& path)
{
	struct stat st{};
	return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool InspectHddImageIsScsi(const std::string& path, bool logDiag)
{
	if (path.empty())
		return false;
	FILE* fp = std::fopen(path.c_str(), "rb");
	if (!fp)
		return false;
	struct stat st{};
	uint64_t sz = (::stat(path.c_str(), &st) == 0 && st.st_size > 0) ? static_cast<uint64_t>(st.st_size) : 0;
	uint8_t hdr[16]{};
	size_t n = std::fread(hdr, 1, sizeof(hdr), fp);
	std::fclose(fp);
	const bool isScsi = (n >= 8 && std::memcmp(hdr, "X68SCSI1", 8) == 0);
	if (logDiag)
	{
		__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag",
			"HDD inspect: size=%llu head=[%02x %02x %02x %02x %02x %02x %02x %02x] scsi=%d path='%s'",
			static_cast<unsigned long long>(sz),
			hdr[0], hdr[1], hdr[2], hdr[3], hdr[4], hdr[5], hdr[6], hdr[7],
			isScsi ? 1 : 0, path.c_str());
	}
	return isScsi;
}

std::string JoinPath(const std::string& a, const std::string& b)
{
	if (a.empty()) return b;
	if (a.back() == '/') return a + b;
	return a + "/" + b;
}

std::string ParentDir(const std::string& path)
{
	std::string p = path;
	while (p.size() > 1 && p.back() == '/')
		p.pop_back();
	auto pos = p.find_last_of('/');
	if (pos == std::string::npos) return p;
	if (pos == 0) return "/";
	return p.substr(0, pos);
}

std::string BuildRomSearchPath(const std::string& romDir, std::string& outBiosName)
{
	std::string x68Sub = JoinPath(romDir, "x68000");
	std::string base = FileExists(JoinPath(x68Sub, "cgrom.dat")) ? x68Sub : romDir;

	if (FileExists(JoinPath(base, "rh-ix0897cezz.ic12")))
		outBiosName = "cz600ce";
	else if (FileExists(JoinPath(base, "iplrom.dat")))
		outBiosName = "ipl10";
	else if (FileExists(JoinPath(base, "iplromxv.dat")))
		outBiosName = "ipl11";
	else if (FileExists(JoinPath(base, "iplromco.dat")))
		outBiosName = "ipl12";
	else if (FileExists(JoinPath(base, "iplrom30.dat")))
		outBiosName = "ipl13";
	else
		outBiosName = "ipl10";

	// Include both romDir and parentDir so both <root>/x68000/* and <root>/keropi/* work cleanly.
	std::string parent = ParentDir(romDir);
	std::string result = romDir;
	if (!parent.empty() && parent != romDir)
		result += ";" + parent;
	return result;
}

} // namespace

AndroidCore& AndroidCore::Instance()
{
	static AndroidCore inst;
	return inst;
}

AndroidCore::~AndroidCore()
{
	Cleanup();
}

void AndroidCore::CheckRomsLocked()
{
	int status = 0;
	const std::string x68Sub = JoinPath(m_romDir, "x68000");
	const bool hasIpl =
		FileExists(JoinPath(x68Sub, "iplrom.dat")) ||
		FileExists(JoinPath(m_romDir, "iplrom.dat")) ||
		FileExists(JoinPath(x68Sub, "rh-ix0897cezz.ic12")) ||
		FileExists(JoinPath(m_romDir, "rh-ix0897cezz.ic12")) ||
		FileExists(JoinPath(x68Sub, "iplromxv.dat")) ||
		FileExists(JoinPath(m_romDir, "iplromxv.dat")) ||
		FileExists(JoinPath(x68Sub, "iplromco.dat")) ||
		FileExists(JoinPath(m_romDir, "iplromco.dat")) ||
		FileExists(JoinPath(x68Sub, "iplrom30.dat")) ||
		FileExists(JoinPath(m_romDir, "iplrom30.dat"));
	const bool hasCg =
		FileExists(JoinPath(x68Sub, "cgrom.dat")) ||
		FileExists(JoinPath(m_romDir, "cgrom.dat"));

	if (hasIpl) status |= ROM_IPL;
	if (hasCg)  status |= ROM_CG;
	m_romStatus = status;
}

bool AndroidCore::Init(const char* romDir, const char* saveDir)
{
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		m_romDir = romDir ? romDir : "";
		m_saveDir = saveDir ? saveDir : "";
		CheckRomsLocked();
	}

	m_sound.Init(48000);
	m_sound.StartStream();
	m_draw.ClearFrame();

	StartEmuThread();
	return true;
}

void AndroidCore::SetRomDir(const char* romDir)
{
	std::lock_guard<std::mutex> lock(stateMutex);
	m_romDir = romDir ? romDir : "";
	CheckRomsLocked();
}

void AndroidCore::ReloadRomsAndReset()
{
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		CheckRomsLocked();
	}
	restartRequested.store(true, std::memory_order_relaxed);
	StopEmuThread();
	StartEmuThread();
}

void AndroidCore::Cleanup()
{
	StopEmuThread();
	m_sound.Cleanup();
}

void AndroidCore::StartEmuThread()
{
	std::lock_guard<std::mutex> lock(threadLifecycleMutex);
	if (threadRunning.load(std::memory_order_relaxed))
		return;
	if (emuThread.joinable())
		emuThread.join();
	stopRequested.store(false, std::memory_order_relaxed);
	restartRequested.store(false, std::memory_order_relaxed);
	threadRunning.store(true, std::memory_order_relaxed);
	emuThread = std::thread(&AndroidCore::EmuThreadMain, this);
}

void AndroidCore::StopEmuThread()
{
	std::lock_guard<std::mutex> lock(threadLifecycleMutex);
	stopRequested.store(true, std::memory_order_relaxed);
	{
		std::lock_guard<std::mutex> ptrLock(machinePtrMutex);
		if (m_machine)
		{
			m_machine->resume();
			m_machine->schedule_exit();
		}
	}
	if (emuThread.joinable())
		emuThread.join();
	threadRunning.store(false, std::memory_order_relaxed);
}

void AndroidCore::EmuThreadMain()
{
	setpriority(PRIO_PROCESS, 0, -4);
	std::string romDir;
	std::string saveDir;
	int romStatus = 0;
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		romDir = m_romDir;
		saveDir = m_saveDir;
		romStatus = m_romStatus;
	}

	if ((romStatus & (ROM_IPL | ROM_CG)) != (ROM_IPL | ROM_CG))
	{
		__android_log_print(ANDROID_LOG_WARN, LOG_TAG,
			"Missing X68000 ROMs in '%s' (status=0x%x); waiting for user selection.", romDir.c_str(), romStatus);
		threadRunning.store(false, std::memory_order_relaxed);
		return;
	}

	std::string biosName;
	std::string searchPath = BuildRomSearchPath(romDir, biosName);
	__android_log_print(ANDROID_LOG_INFO, LOG_TAG,
		"Starting clean X68000 core: rompath='%s' bios='%s' saveDir='%s'",
		searchPath.c_str(), biosName.c_str(), saveDir.c_str());

	int idx = driver_list::find("x68000");
	if (idx < 0)
	{
		__android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "Driver 'x68000' not found in driver_list!");
		threadRunning.store(false, std::memory_order_relaxed);
		return;
	}

	while (!stopRequested.load(std::memory_order_relaxed))
	{
		restartRequested.store(false, std::memory_order_relaxed);
		bool shouldRestart = false;

		int ramMb = 12;
		std::string fdd0;
		std::string fdd1;
		std::string hdd0;
		std::string hdd1;
		{
			std::lock_guard<std::mutex> lock(stateMutex);
			ramMb = std::clamp(m_ramSizeMb, 1, 12);
			fdd0 = mountedFddPath[0];
			fdd1 = mountedFddPath[1];
			hdd0 = mountedHddPath[0];
			hdd1 = mountedHddPath[1];
		}

		try
		{
			emu_options options;
			options.set_system_name("x68000");
			options.set_value(OPTION_MEDIAPATH, searchPath, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_BIOS, biosName, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_NVRAM_DIRECTORY, JoinPath(saveDir, "nvram"), OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_CFG_DIRECTORY, JoinPath(saveDir, "cfg"), OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_STATE_DIRECTORY, JoinPath(saveDir, "state"), OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_SNAPSHOT_DIRECTORY, JoinPath(saveDir, "snap"), OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_SAMPLERATE, 48000, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_VOLUME, 0, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_SKIP_GAMEINFO, true, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_READCONFIG, false, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_WRITECONFIG, false, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_THROTTLE, speedMode.load(std::memory_order_relaxed) != SPEED_SKIP_MAX, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_SPEED, 1.0f, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_AUTOFRAMESKIP, false, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_FRAMESKIP, 0, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_MOUSE, true, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_JOYSTICK, true, OPTION_PRIORITY_CMDLINE);
			options.set_value(OPTION_UPDATEINPAUSE, true, OPTION_PRIORITY_CMDLINE);

			// Configure internal RAM size (lowercase option name required by ram_device::sanitise_option)
			std::string ramOpt = std::to_string(ramMb) + "m";
			if (options.has_slot_option("ram"))
			{
				options.slot_option("ram").specify(ramOpt);
				__android_log_print(ANDROID_LOG_INFO, LOG_TAG, "Configured RAM slot option: %s", ramOpt.c_str());
			}
			else
			{
				__android_log_print(ANDROID_LOG_WARN, LOG_TAG, "RAM slot option 'ram' not found; using driver default");
			}

			// Restore any pre-mounted FDD / SASI or SCSI HDD paths before boot
			if (!fdd0.empty() && options.has_image_option("floppydisk1"))
				options.image_option("floppydisk1").specify(fdd0);
			if (!fdd1.empty() && options.has_image_option("floppydisk2"))
				options.image_option("floppydisk2").specify(fdd1);

			const bool hasScsiRom = FileExists(JoinPath(JoinPath(romDir, "x68k_cz6bs1"), "scsiexrom.bin"));
			const bool wantScsi = (InspectHddImageIsScsi(hdd0, !hdd0.empty()) || InspectHddImageIsScsi(hdd1, !hdd1.empty()));
			const bool useScsiBus = wantScsi && hasScsiRom;
			m_scsiBusActive = useScsiBus;
			if (wantScsi && !hasScsiRom)
			{
				__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag",
					"X68SCSI1 SCSI image detected, but scsiexrom.dat/scsiexrom.bin not found in '%s/x68k_cz6bs1'", romDir.c_str());
			}

			if (useScsiBus && options.has_slot_option("exp1"))
			{
				options.slot_option("exp1").specify("cz6bs1");
				if (!hdd0.empty() && options.has_image_option("harddisk1"))
					options.image_option("harddisk1").specify(hdd0);
				if (!hdd1.empty() && options.has_image_option("harddisk2"))
					options.image_option("harddisk2").specify(hdd1);
			}
			else
			{
				if (!hdd0.empty())
				{
					if (options.has_image_option("sasihd1"))
						options.image_option("sasihd1").specify(hdd0);
					else if (options.has_image_option("sasihd"))
						options.image_option("sasihd").specify(hdd0);
				}
				if (!hdd1.empty() && options.has_image_option("sasihd2"))
					options.image_option("sasihd2").specify(hdd1);
			}

			if (options.has_slot_option("joy1"))
			{
				// Always mount towns6b so 2-button <-> 6-button switching works live without reboot;
				// AndroidOsd::input_update masks 6B/Run/Select lines cleanly when in 2-button mode.
				options.slot_option("joy1").specify("towns6b");
			}

			auto osd = std::make_unique<AndroidOsd>(m_draw, m_sound);
			osd->SetJoypadType(joypadType.load(std::memory_order_relaxed));
			AndroidMameManager manager(options, *osd);

			manager.setOnMachineReady([this, osdPtr = osd.get(), fdd0, fdd1, hdd0, hdd1](running_machine& readyMachine) {
				{
					std::lock_guard<std::mutex> lock(machinePtrMutex);
					m_osd = osdPtr;
					m_machine = &readyMachine;
				}
				osdPtr->SetSpeedMode(speedMode.load(std::memory_order_relaxed));
				osdPtr->SetPaused(paused.load(std::memory_order_relaxed));
				{
					int clk = 10;
					bool udEn = false;
					std::string udPath;
					{
						std::lock_guard<std::mutex> lock(stateMutex);
						clk = m_cpuClockMhz;
						udEn = m_udFontEnabled;
						udPath = m_udFontPath;
					}
					osdPtr->SetCpuClockMhz(clk);
					osdPtr->SetUdFontConfig(udEn, udPath);
				}
				osdPtr->SyncFddState();
				if (!fdd0.empty() && !osdPtr->IsFddMounted(0))
					osdPtr->QueueFddMount(0, fdd0, false);
				if (!fdd1.empty() && !osdPtr->IsFddMounted(1))
					osdPtr->QueueFddMount(1, fdd1, false);
				osdPtr->SyncHddState();
				if (!hdd0.empty() && !osdPtr->IsHddSlotMounted(0))
					osdPtr->QueueHddMount(0, hdd0);
				if (!hdd1.empty() && !osdPtr->IsHddSlotMounted(1))
					osdPtr->QueueHddMount(1, hdd1);
				osdPtr->MarkBooted();
				if (stopRequested.load(std::memory_order_relaxed))
				{
					readyMachine.resume();
					readyMachine.schedule_exit();
				}
				else if (paused.load(std::memory_order_relaxed))
				{
					readyMachine.pause();
				}
			});

			const game_driver& drv = driver_list::driver(static_cast<std::size_t>(idx));
			machine_config config(drv, options);
			running_machine machine(config, manager);

			// Always clear shared pointers and detach render target BEFORE ~running_machine() runs.
			struct MachineScopeGuard
			{
				AndroidCore* core;
				AndroidOsd* osdPtr;
				~MachineScopeGuard()
				{
					{
						std::lock_guard<std::mutex> lock(core->machinePtrMutex);
						core->m_machine = nullptr;
						core->m_osd = nullptr;
					}
					osdPtr->detach_machine();
				}
			} guard{ this, osd.get() };

			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag",
				"Booting x68000: ram=%s bios='%s' fdd0='%s' fdd1='%s'",
				ramOpt.c_str(), biosName.c_str(), fdd0.c_str(), fdd1.c_str());

			int result = machine.run(true);
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "machine.run exited with code %d (hard_reset=%d restart=%d stop=%d)",
				result, machine.hard_reset_pending() ? 1 : 0,
				restartRequested.load(std::memory_order_relaxed) ? 1 : 0,
				stopRequested.load(std::memory_order_relaxed) ? 1 : 0);

			if (!stopRequested.load(std::memory_order_relaxed) &&
				(machine.hard_reset_pending() || restartRequested.load(std::memory_order_relaxed)))
			{
				shouldRestart = true;
			}
		}
		catch (const emu_fatalerror& e)
		{
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "emu_fatalerror: %s", e.what());
		}
		catch (const std::exception& e)
		{
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "std::exception: %s", e.what());
		}
		catch (...)
		{
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "Unknown exception in emulation thread");
		}

		if (shouldRestart)
		{
			m_draw.ClearFrame();
			m_sound.ClearBuffer();
			continue;
		}
		break;
	}

	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		m_machine = nullptr;
		m_osd = nullptr;
	}
	threadRunning.store(false, std::memory_order_relaxed);
}

void AndroidCore::Reset()
{
	bool needStart = false;
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (m_osd)
		{
			paused.store(false, std::memory_order_relaxed);
			m_sound.ClearBuffer();
			m_osd->RequestSoftReset();
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "Hard reset queued via AndroidOsd");
			return;
		}
	}
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		needStart = !threadRunning.load(std::memory_order_relaxed) &&
			((m_romStatus & (ROM_IPL | ROM_CG)) == (ROM_IPL | ROM_CG));
	}
	if (needStart)
	{
		__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "Reset requested while core stopped; restarting emu thread");
		StartEmuThread();
	}
}

void AndroidCore::SetPaused(bool p)
{
	paused.store(p, std::memory_order_relaxed);
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetPaused(p);
}

void AndroidCore::SetFastForward(bool ff)
{
	SetSpeedMode(ff ? SPEED_FF_2X_BGM : SPEED_NORMAL);
}

void AndroidCore::SetSpeedMode(int mode)
{
	speedMode.store(mode, std::memory_order_relaxed);
	actualSpeedX100.store(mode == SPEED_FF_2X_BGM ? 200 : (mode == SPEED_SKIP_MAX ? 400 : 100), std::memory_order_relaxed);
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetSpeedMode(mode);
}

int AndroidCore::GetActualSpeedX100() const
{
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		return m_osd->GetActualSpeedX100();
	return actualSpeedX100.load(std::memory_order_relaxed);
}

bool AndroidCore::MountFdd(int drive, const char* path, bool readOnly)
{
	if (drive < 0 || drive >= 2 || !path || !*path)
		return false;
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		mountedFddPath[drive] = path;
		mountedFddRo[drive] = readOnly;
	}

	std::future<bool> fut;
	bool hasOsd = false;
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (m_osd)
		{
			fut = m_osd->QueueFddMountWithFuture(drive, path, readOnly);
			hasOsd = true;
		}
	}
	if (!hasOsd)
		return true; // Will be loaded on boot via options ("flop1"/"flop2").

	// Wait WITHOUT holding machinePtrMutex to avoid any deadlock.
	auto status = fut.wait_for(std::chrono::milliseconds(1500));
	bool ok = false;
	if (status == std::future_status::ready)
	{
		ok = fut.get();
	}
	else
	{
		__android_log_print(ANDROID_LOG_WARN, LOG_TAG, "Timed out waiting for FDD %d mount (%s)", drive, path);
		ok = false;
	}
	if (!ok)
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		if (mountedFddPath[drive] == path)
			mountedFddPath[drive].clear();
	}
	return ok;
}

bool AndroidCore::UnmountFdd(int drive)
{
	if (drive < 0 || drive >= 2)
		return false;
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		mountedFddPath[drive].clear();
	}
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->QueueFddUnmount(drive);
	return true;
}

bool AndroidCore::MountHdd(int slot, const char* path)
{
	if (slot < 0 || slot >= 2 || !path || !*path)
		return false;

	const bool isScsiImg = InspectHddImageIsScsi(path, true);
	std::string romDir;
	std::string otherHdd;
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		romDir = m_romDir;
		mountedHddPath[slot] = path;
		otherHdd = mountedHddPath[1 - slot];
	}
	const bool hasScsiRom = FileExists(JoinPath(JoinPath(romDir, "x68k_cz6bs1"), "scsiexrom.bin"));
	const bool needScsiBus = (isScsiImg || InspectHddImageIsScsi(otherHdd, false)) && hasScsiRom;

	if (isScsiImg && !hasScsiRom)
	{
		__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag",
			"Cannot boot X68SCSI1 image '%s': scsiexrom.dat missing from BIOS folder", path);
	}

	if (needScsiBus != m_scsiBusActive)
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (m_machine)
		{
			restartRequested.store(true, std::memory_order_relaxed);
			m_machine->resume();
			m_machine->schedule_hard_reset();
			__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag",
				"Switching HDD bus mode (scsi=%d) and restarting for '%s'", needScsiBus ? 1 : 0, path);
			return true;
		}
	}

	std::future<bool> fut;
	bool hasOsd = false;
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (m_osd)
		{
			fut = m_osd->QueueHddMountWithFuture(slot, path);
			hasOsd = true;
		}
	}
	if (!hasOsd)
		return true;

	auto status = fut.wait_for(std::chrono::milliseconds(1500));
	bool ok = (status == std::future_status::ready) && fut.get();
	if (!ok)
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		if (mountedHddPath[slot] == path)
			mountedHddPath[slot].clear();
	}
	return ok;
}

bool AndroidCore::UnmountHdd(int slot)
{
	if (slot < 0 || slot >= 2)
		return false;
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		mountedHddPath[slot].clear();
	}
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->QueueHddUnmount(slot);
	return true;
}

bool AndroidCore::SaveSnapshot(const char* path)
{
	if (!path || !*path)
		return false;
	std::future<bool> fut;
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (!m_osd || !m_machine)
			return false;
		fut = m_osd->QueueSaveStateWithFuture(path);
	}
	auto status = fut.wait_for(std::chrono::seconds(5));
	const bool ok = (status == std::future_status::ready) && fut.get();
	__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "SaveSnapshot '%s': %s", path, ok ? "OK" : "FAIL/TIMEOUT");
	return ok;
}

bool AndroidCore::LoadSnapshot(const char* path)
{
	if (!path || !*path)
		return false;
	std::future<bool> fut;
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (!m_osd || !m_machine)
			return false;
		fut = m_osd->QueueLoadStateWithFuture(path);
	}
	auto status = fut.wait_for(std::chrono::seconds(5));
	const bool ok = (status == std::future_status::ready) && fut.get();
	__android_log_print(ANDROID_LOG_ERROR, "X68KCleanDiag", "LoadSnapshot '%s': %s", path, ok ? "OK" : "FAIL/TIMEOUT");
	return ok;
}

void AndroidCore::SetMachineConfig(int cpuClockMhz, int ramSizeMb, int, int, bool, bool, bool)
{
	int clampedRam = std::clamp(ramSizeMb, 1, 12);
	int clampedMhz = std::clamp(cpuClockMhz, 10, 33);
	bool ramChanged = false;
	bool clkChanged = false;
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		if (m_ramSizeMb != clampedRam)
		{
			m_ramSizeMb = clampedRam;
			ramChanged = true;
		}
		if (m_cpuClockMhz != clampedMhz)
		{
			m_cpuClockMhz = clampedMhz;
			clkChanged = true;
		}
	}
	if (clkChanged && !ramChanged)
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (m_osd)
			m_osd->SetCpuClockMhz(clampedMhz);
	}
	if (ramChanged)
	{
		std::lock_guard<std::mutex> lock(machinePtrMutex);
		if (m_machine)
		{
			restartRequested.store(true, std::memory_order_relaxed);
			m_machine->schedule_hard_reset();
			__android_log_print(ANDROID_LOG_INFO, LOG_TAG, "RAM size changed to %dMB; scheduling cold restart", clampedRam);
		}
	}
}

void AndroidCore::SetAudioConfig(bool warmLpf, bool monoOutput)
{
	m_sound.SetDspConfig(warmLpf, monoOutput);
}

void AndroidCore::SetUdFontConfig(bool enabled, const char* path)
{
	std::string p = path ? path : "";
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		m_udFontEnabled = enabled;
		m_udFontPath = p;
	}
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetUdFontConfig(enabled, p);
}

void AndroidCore::SyncKeysToOsd()
{
	uint8_t merged[128]{};
	{
		std::lock_guard<std::mutex> lock(keyMutex);
		for (int sc = 0; sc < 128; ++sc)
			merged[sc] = ((keyState[0][sc] != 0) || (keyState[1][sc] != 0)) ? 1 : 0;
	}
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SyncAllKeys(merged);
}

void AndroidCore::SetKey(int source, int scancode, bool pressed)
{
	if (source < 0 || source > 1 || scancode < 0 || scancode >= 128)
		return;
	bool down = false;
	{
		std::lock_guard<std::mutex> lock(keyMutex);
		keyState[source][scancode] = pressed ? 1 : 0;
		down = (keyState[0][scancode] != 0) || (keyState[1][scancode] != 0);
	}
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->QueueKey(scancode, down);
}

bool AndroidCore::ToggleLockKey(int scancode)
{
	bool newState = false;
	if (scancode == 0x5D)
	{
		lockCaps = !lockCaps;
		newState = lockCaps;
	}
	else if (scancode == 0x5B)
	{
		lockKana = !lockKana;
		newState = lockKana;
	}
	SetKey(0, scancode, true);
	SetKey(0, scancode, false);
	return newState;
}

void AndroidCore::ClearKeys(int source)
{
	if (source < 0 || source > 1)
		return;
	{
		std::lock_guard<std::mutex> lock(keyMutex);
		std::memset(keyState[source], 0, sizeof(keyState[source]));
	}
	SyncKeysToOsd();
}

void AndroidCore::SetPadMask(int mask)
{
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetPadMask(mask);
}

void AndroidCore::SetJoypadType(int type)
{
	joypadType.store(type, std::memory_order_relaxed);
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetJoypadType(type);
}

void AndroidCore::SetCyberStickState(int stickX, int stickY, int throttle, int buttons)
{
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetCyberStickState(stickX, stickY, throttle, buttons);
}

void AndroidCore::SetMouseEnabled(bool enabled)
{
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetMouseEnabled(enabled);
}

void AndroidCore::AddMouseDelta(int dx, int dy)
{
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->AddMouseDelta(dx, dy);
}

void AndroidCore::SetMouseButtons(int btnMask)
{
	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
		m_osd->SetMouseButtons(btnMask);
}

void AndroidCore::EnsureAudioActive()
{
	m_sound.EnsureActive();
}

void AndroidCore::ReopenAudio()
{
	m_sound.ReopenStream();
}

int AndroidCore::GetStatusFlags() const
{
	int flags = 0;
	if (paused.load(std::memory_order_relaxed))
		flags |= STATUS_PAUSED;
	int sm = speedMode.load(std::memory_order_relaxed);
	if (sm == SPEED_FF_2X_BGM) flags |= STATUS_FAST_FORWARD;
	if (sm == SPEED_SKIP_MAX)  flags |= STATUS_SKIP_MODE;

	std::lock_guard<std::mutex> lock(machinePtrMutex);
	if (m_osd)
	{
		if (m_osd->IsCoreBooted())  flags |= STATUS_CORE_BOOTED;
		if (m_osd->IsFddActive(0))  flags |= STATUS_FD1_ACTIVE;
		if (m_osd->IsFddActive(1))  flags |= STATUS_FD2_ACTIVE;
		if (m_osd->IsHddActive())   flags |= STATUS_HDD_ACTIVE;
		if (m_osd->IsFddMounted(0)) flags |= STATUS_FD1_MOUNTED;
		if (m_osd->IsFddMounted(1)) flags |= STATUS_FD2_MOUNTED;
		if (m_osd->IsHddMounted())  flags |= STATUS_HDD_MOUNTED;
		if (m_osd->IsCapsLedOn())   flags |= STATUS_CAPS_LED;
		if (m_osd->IsKanaLedOn())   flags |= STATUS_KANA_LED;
	}
	return flags;
}

int AndroidCore::GetRomStatus() const
{
	std::lock_guard<std::mutex> lock(stateMutex);
	return m_romStatus;
}
