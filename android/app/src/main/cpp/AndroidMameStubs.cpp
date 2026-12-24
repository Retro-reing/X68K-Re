// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
// Clean POSIX/Android stubs and driver/format tables for the permissive-only X68000 core.

#include "emu.h"
#include "drivenum.h"
#include "http.h"
#include "main.h"
#include "osdcore.h"
#include "modules/lib/osdlib.h"
#include "formats/all.h"
#include "formats/dim_dsk.h"
#include "formats/xdf_dsk.h"
#include "formats/d88_dsk.h"

#include <android/log.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <string>
#include <system_error>
#include <vector>

#define LOG_TAG "X68KCleanCore"

// -----------------------------------------------------------------------------
// Driver list (strictly sorted by driver.name for binary search!)
// -----------------------------------------------------------------------------
GAME_EXTERN(___empty);
GAME_EXTERN(x68000);

game_driver const *const driver_list::s_drivers_sorted[] =
{
	&GAME_NAME(___empty),
	&GAME_NAME(x68000),
};

std::size_t const driver_list::s_driver_count = std::size(driver_list::s_drivers_sorted);

// -----------------------------------------------------------------------------
// Compiled-in floppy formats (X68000 permissive BSD-3-Clause only)
// -----------------------------------------------------------------------------
void mame_formats_full_list(mame_formats_enumerator &en)
{
	en.category("Sharp X68000");
	en.add(FLOPPY_DIM_FORMAT);
	en.add(FLOPPY_XDF_FORMAT);
	en.add(FLOPPY_2HC_FORMAT);
	en.add(FLOPPY_D88_FORMAT);
}

// -----------------------------------------------------------------------------
// emulator_info implementation
// -----------------------------------------------------------------------------
const char *emulator_info::get_appname() { return "X68K | Re"; }
const char *emulator_info::get_appname_lower() { return "x68kre"; }
const char *emulator_info::get_configname() { return "x68kre"; }
const char *emulator_info::get_copyright() { return "Copyright (c) 2026 Retro-reing"; }
const char *emulator_info::get_copyright_info() { return "Copyright (c) 2026 Retro-reing / BSD-3-Clause Core"; }
const char *emulator_info::get_bare_build_version() { return "0.1.0-proto"; }
const char *emulator_info::get_build_version() { return "0.1.0-proto (Clean)"; }
void emulator_info::display_ui_chooser(running_machine &) {}
int emulator_info::start_frontend(emu_options &, osd_interface &, std::vector<std::string> &) { return 0; }
int emulator_info::start_frontend(emu_options &, osd_interface &, int, char *[]) { return 0; }
bool emulator_info::draw_user_interface(running_machine &) { return false; }
void emulator_info::periodic_check() {}
bool emulator_info::frame_hook() { return false; }
void emulator_info::sound_hook(const std::map<std::string, std::vector<std::pair<const float *, int>>> &) {}
void emulator_info::layout_script_cb(layout_file &, const char *) {}
bool emulator_info::standalone() { return true; }

// -----------------------------------------------------------------------------
// http_manager no-op stub (avoids asio/http/websocket dependencies)
// -----------------------------------------------------------------------------
namespace webpp { class http_server {}; class ws_server {}; struct Connection {}; }
http_manager::http_manager(bool, short, const char *) : m_active(false) {}
http_manager::~http_manager() = default;
void http_manager::clear() {}
void http_manager::add_template(const std::string &, substitution, char, char) {}
void http_manager::remove_template(const std::string &) {}
void http_manager::serve_template(http_request_ptr, http_response_ptr, const std::string &, substitution, char, char) {}
void http_manager::serve_document(http_request_ptr, http_response_ptr, const std::string &) {}
void http_manager::add_http_handler(const std::string &, http_handler) {}
void http_manager::remove_http_handler(const std::string &) {}
http_manager::websocket_endpoint_ptr http_manager::add_endpoint(
	const std::string &, websocket_open_handler, websocket_message_handler, websocket_close_handler, websocket_error_handler)
{
	return nullptr;
}
void http_manager::remove_endpoint(const std::string &) {}

// -----------------------------------------------------------------------------
// Clean POSIX osdcore helpers (no SDL, no Qt, no Windows deps)
// -----------------------------------------------------------------------------
const char *osd_getenv(const char *name)
{
	return name ? std::getenv(name) : nullptr;
}

int osd_getpid() noexcept
{
	return static_cast<int>(getpid());
}

int osd_uchar_from_osdchar(char32_t *uchar, const char *osdchar, size_t count)
{
	if (!uchar || !osdchar || count == 0)
		return 0;
	unsigned char c0 = static_cast<unsigned char>(osdchar[0]);
	if (c0 < 0x80)
	{
		*uchar = c0;
		return 1;
	}
	if ((c0 & 0xE0) == 0xC0 && count >= 2)
	{
		*uchar = ((c0 & 0x1F) << 6) | (static_cast<unsigned char>(osdchar[1]) & 0x3F);
		return 2;
	}
	if ((c0 & 0xF0) == 0xE0 && count >= 3)
	{
		*uchar = ((c0 & 0x0F) << 12) |
			((static_cast<unsigned char>(osdchar[1]) & 0x3F) << 6) |
			(static_cast<unsigned char>(osdchar[2]) & 0x3F);
		return 3;
	}
	if ((c0 & 0xF8) == 0xF0 && count >= 4)
	{
		*uchar = ((c0 & 0x07) << 18) |
			((static_cast<unsigned char>(osdchar[1]) & 0x3F) << 12) |
			((static_cast<unsigned char>(osdchar[2]) & 0x3F) << 6) |
			(static_cast<unsigned char>(osdchar[3]) & 0x3F);
		return 4;
	}
	*uchar = c0;
	return 1;
}

void osd_break_into_debugger(const char *message)
{
	__android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "osd_break_into_debugger: %s", message ? message : "(null)");
}

std::pair<std::error_condition, unsigned> osd_get_cache_line_size() noexcept
{
	return { std::error_condition(), 64U };
}

void osd_set_aggressive_input_focus(bool)
{
}

// -----------------------------------------------------------------------------
// Clean POSIX osdlib helpers (replaces osdlib_unix.cpp to avoid SDL)
// -----------------------------------------------------------------------------
void osd_process_kill()
{
	std::abort();
}

int osd_setenv(const char *name, const char *value, int overwrite)
{
	if (!name)
		return -1;
	return ::setenv(name, value ? value : "", overwrite);
}

std::string osd_get_clipboard_text() noexcept
{
	return {};
}

std::error_condition osd_set_clipboard_text(std::string_view) noexcept
{
	return std::make_error_condition(std::errc::not_supported);
}

namespace osd {

bool invalidate_instruction_cache(void const *start, std::size_t size) noexcept
{
#if defined(__aarch64__) || defined(__arm__)
	if (start && size > 0)
	{
		auto *begin = const_cast<char *>(static_cast<char const *>(start));
		__builtin___clear_cache(begin, begin + size);
	}
#else
	(void)start;
	(void)size;
#endif
	return true;
}

static int intent_to_prot(unsigned intent) noexcept
{
	int prot = PROT_NONE;
	if (intent & virtual_memory_allocation::READ)    prot |= PROT_READ;
	if (intent & virtual_memory_allocation::WRITE)   prot |= PROT_WRITE;
	if (intent & virtual_memory_allocation::EXECUTE) prot |= PROT_EXEC;
	return prot;
}

void *virtual_memory_allocation::do_alloc(std::initializer_list<std::size_t> blocks, unsigned intent, std::size_t &size, std::size_t &page_size) noexcept
{
	long ps = sysconf(_SC_PAGESIZE);
	page_size = (ps > 0) ? static_cast<std::size_t>(ps) : 4096U;
	std::size_t total = 0;
	for (std::size_t b : blocks)
		total += ((b + page_size - 1U) / page_size) * page_size;
	if (total == 0)
		total = page_size;
	void *ptr = mmap(nullptr, total, intent_to_prot(intent), MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (ptr == MAP_FAILED)
	{
		size = 0;
		return nullptr;
	}
	size = total;
	return ptr;
}

void virtual_memory_allocation::do_free(void *start, std::size_t size) noexcept
{
	if (start && size > 0)
		munmap(start, size);
}

bool virtual_memory_allocation::do_set_access(void *start, std::size_t size, unsigned access) noexcept
{
	return mprotect(start, size, intent_to_prot(access)) == 0;
}

class android_dynamic_module : public dynamic_module
{
public:
	explicit android_dynamic_module(void *handle) : m_handle(handle) {}
	~android_dynamic_module() override
	{
		if (m_handle)
			dlclose(m_handle);
	}

protected:
	generic_fptr_t get_symbol_address(char const *symbol) override
	{
		return m_handle ? reinterpret_cast<generic_fptr_t>(dlsym(m_handle, symbol)) : nullptr;
	}

private:
	void *m_handle;
};

dynamic_module::ptr dynamic_module::open(std::vector<std::string> &&libraries)
{
	for (const auto &lib : libraries)
	{
		void *h = dlopen(lib.c_str(), RTLD_LAZY);
		if (h)
			return std::make_unique<android_dynamic_module>(h);
	}
	return nullptr;
}

} // namespace osd

// -----------------------------------------------------------------------------
// Clean synchronous osd_work_* implementation (zero external deps, deterministic)
// -----------------------------------------------------------------------------
struct osd_work_queue
{
	int flags;
};

struct osd_work_item
{
	void *result;
};

osd_work_queue *osd_work_queue_alloc(int flags)
{
	return new osd_work_queue{ flags };
}

int osd_work_queue_items(osd_work_queue *)
{
	return 0;
}

int osd_work_queue_thread_count(osd_work_queue *)
{
	return 0;
}

bool osd_work_queue_wait(osd_work_queue *, osd_ticks_t)
{
	return true;
}

void osd_work_queue_free(osd_work_queue *queue)
{
	delete queue;
}

osd_work_item *osd_work_item_queue_multiple(osd_work_queue *, osd_work_callback callback, int32_t numitems, void *parambase, int32_t paramstep, uint32_t flags)
{
	void *lastResult = nullptr;
	auto *param = static_cast<uint8_t *>(parambase);
	for (int32_t i = 0; i < numitems; ++i)
	{
		lastResult = callback ? callback(param, 0) : nullptr;
		param += paramstep;
	}
	if (flags & WORK_ITEM_FLAG_AUTO_RELEASE)
		return nullptr;
	return new osd_work_item{ lastResult };
}

osd_work_item *osd_work_item_queue_list(osd_work_queue *, osd_work_callback callback, int32_t numitems, void *const *params, uint32_t flags)
{
	void *lastResult = nullptr;
	for (int32_t i = 0; i < numitems; ++i)
		lastResult = callback ? callback(params[i], 0) : nullptr;
	if ((flags & WORK_ITEM_FLAG_AUTO_RELEASE) || numitems <= 0)
		return nullptr;
	return new osd_work_item{ lastResult };
}

bool osd_work_item_wait(osd_work_item *, osd_ticks_t)
{
	return true;
}

void *osd_work_item_result(osd_work_item *item)
{
	return item ? item->result : nullptr;
}

void osd_work_item_release(osd_work_item *item)
{
	delete item;
}
