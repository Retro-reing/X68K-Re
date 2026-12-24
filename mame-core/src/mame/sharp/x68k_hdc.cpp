// license:BSD-3-Clause
// copyright-holders:Barry Rodewald
/*
    X68000 custom SASI / SxSI Hard Disk controller

 0xe96001 (R/W) - SASI data I/O
 0xe96003 (W)   - SEL signal high (0)
 0xe96003 (R)   - SASI status
                  - bit 4 = MSG - if 1, content of data line is a message
                  - bit 3 = Command / Data - if 1, content of data line is a command or status, otherwise it is data.
                  - bit 2 = I/O - if 0, Host -> Controller (Output), otherwise Controller -> Host (Input).
                  - bit 1 = BSY - if 1, HD is busy.
                  - bit 0 = REQ - if 1, host is demanding data transfer to the host.
 0xe96005 (W/O) - SASI bus reset
 0xe96007 (W/O) - SEL signal low (1)
*/

#include "emu.h"
#include "x68k_hdc.h"
#include "imagedev/harddriv.h"
#include "image.h"

#include <algorithm>
#include <cstring>

ALLOW_SAVE_TYPE(x68k_hdc_image_device::sasi_phase);

DEFINE_DEVICE_TYPE(X68KHDC, x68k_hdc_image_device, "x68k_hdc_image", "SASI Hard Disk")

x68k_hdc_image_device::x68k_hdc_image_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: harddisk_image_base_device(mconfig, X68KHDC, tag, owner, clock)
	, m_drq_callback(*this)
	, m_irq_callback(*this)
{
}

x68k_hdc_image_device *x68k_hdc_image_device::unit_device(int unit)
{
	if (unit == 0)
		return this;
	if (unit == 1)
		return m_slave;
	return nullptr;
}

bool x68k_hdc_image_device::exists_unit(int unit) const
{
	if (unit == 0)
		return exists();
	if (unit == 1 && m_slave)
		return m_slave->exists();
	return false;
}

bool x68k_hdc_image_device::consume_activity()
{
	bool const act = m_recent_activity;
	m_recent_activity = false;
	return act;
}

void x68k_hdc_image_device::update_lines()
{
	bool const req = (m_status_port & SASI_STATUS_REQ) != 0;
	bool const data_phase = (m_phase == sasi_phase::READ || m_phase == sasi_phase::WRITE);
	bool const ctrl_in_phase = (m_phase == sasi_phase::STATUS || m_phase == sasi_phase::MESSAGE);
	m_drq_callback(req && data_phase);
	m_irq_callback(req && ctrl_in_phase);
}

void x68k_hdc_image_device::enter_status_phase(u8 status)
{
	m_phase = sasi_phase::STATUS;
	m_status = status;
	m_status_port &= ~(SASI_STATUS_REQ | SASI_STATUS_MSG);
	m_status_port |= SASI_STATUS_BSY | SASI_STATUS_IO | SASI_STATUS_CD;
	update_lines();
	m_req_timer->adjust(attotime::from_nsec(450));
}

TIMER_CALLBACK_MEMBER(x68k_hdc_image_device::req_timer_callback)
{
	if (m_phase == sasi_phase::BUSFREE)
	{
		update_lines();
		return;
	}
	m_status_port |= SASI_STATUS_REQ;
	update_lines();
}

void x68k_hdc_image_device::device_start()
{
	m_status = 0x00;
	m_status_port = 0x00;
	m_phase = sasi_phase::BUSFREE;
	m_selected_unit = 0;
	m_recent_activity = false;
	m_req_timer = timer_alloc(FUNC(x68k_hdc_image_device::req_timer_callback), this);

	save_item(NAME(m_phase));
	save_item(NAME(m_status_port));
	save_item(NAME(m_status));
	save_item(NAME(m_command));
	save_item(NAME(m_sense_key));
	save_item(NAME(m_sense_lba));
	save_item(NAME(m_data_buf));
	save_item(NAME(m_sector_buf));
	save_item(NAME(m_cur_lba));
	save_item(NAME(m_read_from_buf));
	save_item(NAME(m_write_discard));
	save_item(NAME(m_selected_unit));
	save_item(NAME(m_command_byte_count));
	save_item(NAME(m_command_byte_total));
	save_item(NAME(m_current_command));
	save_item(NAME(m_transfer_byte_count));
	save_item(NAME(m_transfer_byte_total));
}

void x68k_hdc_image_device::device_reset()
{
	m_status = 0x00;
	m_status_port = 0x00;
	m_phase = sasi_phase::BUSFREE;
	m_selected_unit = 0;
	m_sense_key = 0;
	m_sense_lba = 0;
	m_cur_lba = 0;
	m_read_from_buf = false;
	m_write_discard = false;
	m_command_byte_count = 0;
	m_command_byte_total = 0;
	m_transfer_byte_count = 0;
	m_transfer_byte_total = 0;
	m_diag_cmd_log_count = 0;
	m_recent_activity = false;
	if (m_req_timer)
		m_req_timer->enable(false);
	update_lines();
}

std::pair<std::error_condition, std::string> x68k_hdc_image_device::call_create(int format_type, util::option_resolution *format_options)
{
	unsigned char sectordata[256]{};
	for (int x = 0; x < 0x013c98; x++) // 0x13c98 = 20MB SASI HD (256B blocks)
	{
		if (fwrite(sectordata, 256) < 256)
			return std::make_pair(image_error::UNSPECIFIED, std::string());
	}
	return std::make_pair(std::error_condition(), std::string());
}

void x68k_hdc_image_device::hdc_w(offs_t offset, u8 data)
{
	switch (offset)
	{
	case 0x00: // $E96001: SASI data I/O
		if (m_phase == sasi_phase::WRITE)
		{
			if (!m_write_discard)
			{
				x68k_hdc_image_device *target = unit_device(m_selected_unit);
				if (!target || !target->exists())
				{
					m_sense_key = 0x04;
					enter_status_phase(0x02);
					return;
				}
				m_sector_buf[m_transfer_byte_count & 0xffu] = data;
				if ((m_transfer_byte_count & 0xffu) == 0xffu)
				{
					u64 const byte_off = u64(m_cur_lba + (m_transfer_byte_count >> 8)) * 256u;
					target->fseek(byte_off, SEEK_SET);
					target->fwrite(m_sector_buf, 256);
				}
				m_recent_activity = true;
			}

			m_status_port &= ~SASI_STATUS_REQ;
			update_lines();
			m_transfer_byte_count++;
			if (m_transfer_byte_count >= m_transfer_byte_total)
			{
				enter_status_phase(0x00);
			}
			else
			{
				m_req_timer->adjust(attotime::from_nsec(450));
			}
			return;
		}

		if (m_phase == sasi_phase::COMMAND)
		{
			if (m_command_byte_count == 0)
			{
				m_current_command = data;
				switch (data >> 5)
				{
				case 0:  m_command_byte_total = 6;  break; // Group 0 (0x00..0x1F)
				case 1:  m_command_byte_total = 10; break; // Group 1 (0x20..0x3F)
				case 2:  m_command_byte_total = 10; break; // Group 2 (0x40..0x5F)
				case 5:  m_command_byte_total = 12; break; // Group 5 (0xA0..0xBF)
				default: m_command_byte_total = 6;  break; // Group 6/7 (0xC0..0xFF, e.g. 0xC2 SPECIFY)
				}
			}

			if (m_command_byte_count < std::size(m_command))
				m_command[m_command_byte_count] = data;

			m_status_port &= ~SASI_STATUS_REQ;
			update_lines();
			m_command_byte_count++;

			if (m_command_byte_count < m_command_byte_total)
			{
				m_req_timer->adjust(attotime::from_nsec(450));
				return;
			}

			// Full CDB received: decode LUN (0 = HDD 0, 1 = HDD 1)
			m_selected_unit = (m_command[1] >> 5) & 0x07;
			x68k_hdc_image_device *target = unit_device(m_selected_unit);
			bool const has_unit = (target != nullptr && target->exists());
			u64 const img_len = has_unit ? target->length() : 0;
			u64 const total_blocks = img_len / 256u;

			m_read_from_buf = false;
			m_write_discard = false;
			m_transfer_byte_count = 0;
			m_transfer_byte_total = 0;

			auto start_data_in = [&](u32 total_bytes) {
				if (total_bytes == 0)
				{
					enter_status_phase(0x00);
					return;
				}
				m_transfer_byte_count = 0;
				m_transfer_byte_total = total_bytes;
				m_phase = sasi_phase::READ;
				m_status_port |= SASI_STATUS_IO;
				m_status_port &= ~(SASI_STATUS_CD | SASI_STATUS_MSG | SASI_STATUS_REQ);
				update_lines();
				m_req_timer->adjust(attotime::from_nsec(450));
			};

			auto start_data_out = [&](u32 total_bytes) {
				if (total_bytes == 0)
				{
					enter_status_phase(0x00);
					return;
				}
				m_transfer_byte_count = 0;
				m_transfer_byte_total = total_bytes;
				m_phase = sasi_phase::WRITE;
				m_status_port &= ~(SASI_STATUS_IO | SASI_STATUS_CD | SASI_STATUS_MSG | SASI_STATUS_REQ);
				update_lines();
				m_req_timer->adjust(attotime::from_nsec(450));
			};

			u32 diag_lba = 0;
			u32 diag_blocks = 0;

			switch (m_command[0])
			{
			case SASI_CMD_TEST_UNIT_READY:
			case SASI_CMD_REZERO_UNIT:
			case SASI_CMD_RESERVE_UNIT:
			case SASI_CMD_RELEASE_UNIT:
			case SASI_CMD_START_STOP_UNIT:
			case SASI_CMD_PREVENT_REMOVAL:
				if (!has_unit)
				{
					m_sense_key = 0x04;
					enter_status_phase(0x02);
				}
				else
				{
					m_sense_key = 0x00;
					enter_status_phase(0x00);
				}
				break;

			case SASI_CMD_REQUEST_SENSE:
				m_data_buf[0] = has_unit ? m_sense_key : 0x04;
				m_data_buf[1] = u8((m_sense_lba >> 16) & 0x1f) | u8((m_selected_unit & 7) << 5);
				m_data_buf[2] = u8((m_sense_lba >> 8) & 0xff);
				m_data_buf[3] = u8(m_sense_lba & 0xff);
				std::memset(&m_data_buf[4], 0, 14);
				m_sense_key = 0x00;
				m_read_from_buf = true;
				start_data_in((m_command[4] == 0) ? 4u : std::min<u32>(18u, m_command[4]));
				break;

			case SASI_CMD_INQUIRY:
				if (!has_unit)
				{
					m_sense_key = 0x04;
					enter_status_phase(0x02);
				}
				else
				{
					std::memset(m_data_buf, 0, 36);
					m_data_buf[0] = 0x00; // Direct-access block device
					m_data_buf[2] = 0x01; // SCSI-1 / CCS
					m_data_buf[3] = 0x01;
					m_data_buf[4] = 31;   // Additional length
					std::memcpy(&m_data_buf[8],  "SHARP   ", 8);
					std::memcpy(&m_data_buf[16], "CZ-600 SASI HD  ", 16);
					std::memcpy(&m_data_buf[32], "1.00", 4);
					m_read_from_buf = true;
					start_data_in(std::min<u32>(36u, m_command[4]));
				}
				break;

			case SASI_CMD_MODE_SENSE:
				if (!has_unit)
				{
					m_sense_key = 0x04;
					enter_status_phase(0x02);
				}
				else
				{
					std::memset(m_data_buf, 0, 24);
					u32 const blks = u32(std::min<u64>(total_blocks, 0x00ffffffULL));
					m_data_buf[0] = 11;   // Mode data length
					m_data_buf[3] = 8;    // Block descriptor length
					m_data_buf[5] = u8((blks >> 16) & 0xff);
					m_data_buf[6] = u8((blks >> 8) & 0xff);
					m_data_buf[7] = u8(blks & 0xff);
					m_data_buf[9]  = 0x00;
					m_data_buf[10] = 0x01; // 256 bytes/sector
					m_data_buf[11] = 0x00;
					m_read_from_buf = true;
					start_data_in(std::min<u32>(12u, m_command[4]));
				}
				break;

			case SASI_CMD_READ_CAPACITY:
				if (!has_unit || total_blocks == 0)
				{
					m_sense_key = 0x04;
					enter_status_phase(0x02);
				}
				else
				{
					u32 const last_lba = u32(std::min<u64>(total_blocks - 1, 0xffffffffULL));
					m_data_buf[0] = u8((last_lba >> 24) & 0xff);
					m_data_buf[1] = u8((last_lba >> 16) & 0xff);
					m_data_buf[2] = u8((last_lba >> 8) & 0xff);
					m_data_buf[3] = u8(last_lba & 0xff);
					m_data_buf[4] = 0x00;
					m_data_buf[5] = 0x00;
					m_data_buf[6] = 0x01; // 256 bytes/sector
					m_data_buf[7] = 0x00;
					m_read_from_buf = true;
					start_data_in(8u);
				}
				break;

			case SASI_CMD_SPECIFY:
			case SASI_CMD_MODE_SELECT:
				m_write_discard = true;
				start_data_out((m_command[0] == SASI_CMD_SPECIFY) ? 10u : u32(m_command[4]));
				break;

			case SASI_CMD_READ:
			case SASI_CMD_READ_10:
				{
					u32 const lba = (m_command[0] == SASI_CMD_READ_10)
						? ((u32(m_command[2]) << 24) | (u32(m_command[3]) << 16) | (u32(m_command[4]) << 8) | u32(m_command[5]))
						: (((u32(m_command[1]) & 0x1fu) << 16) | (u32(m_command[2]) << 8) | u32(m_command[3]));
					u32 const blocks = (m_command[0] == SASI_CMD_READ_10)
						? ((u32(m_command[7]) << 8) | u32(m_command[8]))
						: ((m_command[4] == 0) ? 256u : u32(m_command[4]));
					diag_lba = lba;
					diag_blocks = blocks;

					if (!has_unit)
					{
						m_sense_key = 0x04;
						enter_status_phase(0x02);
					}
					else if (u64(lba) >= total_blocks || (blocks > 0 && (u64(lba) + blocks) > total_blocks))
					{
						m_sense_key = 0x21; // Illegal block address (used by X68000 SASI 10/20/40MB capacity probe)
						m_sense_lba = lba;
						enter_status_phase(0x02);
					}
					else
					{
						m_cur_lba = lba;
						m_recent_activity = true;
						start_data_in(blocks * 256u);
					}
				}
				break;

			case SASI_CMD_WRITE:
			case SASI_CMD_WRITE_10:
				{
					u32 const lba = (m_command[0] == SASI_CMD_WRITE_10)
						? ((u32(m_command[2]) << 24) | (u32(m_command[3]) << 16) | (u32(m_command[4]) << 8) | u32(m_command[5]))
						: (((u32(m_command[1]) & 0x1fu) << 16) | (u32(m_command[2]) << 8) | u32(m_command[3]));
					u32 const blocks = (m_command[0] == SASI_CMD_WRITE_10)
						? ((u32(m_command[7]) << 8) | u32(m_command[8]))
						: ((m_command[4] == 0) ? 256u : u32(m_command[4]));
					diag_lba = lba;
					diag_blocks = blocks;

					if (!has_unit)
					{
						m_sense_key = 0x04;
						enter_status_phase(0x02);
					}
					else if (u64(lba) >= total_blocks || (blocks > 0 && (u64(lba) + blocks) > total_blocks))
					{
						m_sense_key = 0x21;
						m_sense_lba = lba;
						enter_status_phase(0x02);
					}
					else
					{
						m_cur_lba = lba;
						m_recent_activity = true;
						start_data_out(blocks * 256u);
					}
				}
				break;

			case SASI_CMD_SEEK:
			case SASI_CMD_SEEK_10:
			case SASI_CMD_VERIFY_10:
				{
					u32 const lba = (m_command[0] == SASI_CMD_SEEK)
						? (((u32(m_command[1]) & 0x1fu) << 16) | (u32(m_command[2]) << 8) | u32(m_command[3]))
						: ((u32(m_command[2]) << 24) | (u32(m_command[3]) << 16) | (u32(m_command[4]) << 8) | u32(m_command[5]));
					diag_lba = lba;
					if (!has_unit)
					{
						m_sense_key = 0x04;
						enter_status_phase(0x02);
					}
					else if (u64(lba) >= total_blocks)
					{
						m_sense_key = 0x21;
						m_sense_lba = lba;
						enter_status_phase(0x02);
					}
					else
					{
						m_recent_activity = true;
						enter_status_phase(0x00);
					}
				}
				break;

			case SASI_CMD_FORMAT_UNIT:
			case SASI_CMD_FORMAT_UNIT_06:
				{
					u32 const lba = ((u32(m_command[1]) & 0x1fu) << 16) | (u32(m_command[2]) << 8) | u32(m_command[3]);
					diag_lba = lba;
					if (!has_unit)
					{
						m_sense_key = 0x04;
						enter_status_phase(0x02);
					}
					else if (u64(lba) >= total_blocks)
					{
						m_sense_key = 0x21;
						m_sense_lba = lba;
						enter_status_phase(0x02);
					}
					else
					{
						std::vector<u8> zero_track(256 * 33, 0);
						u64 const byte_off = u64(lba) * 256u;
						u64 const max_write = std::min<u64>(zero_track.size(), img_len - byte_off);
						target->fseek(byte_off, SEEK_SET);
						if (max_write > 0)
							target->fwrite(zero_track.data(), static_cast<u32>(max_write));
						m_recent_activity = true;
						enter_status_phase(0x00);
					}
				}
				break;

			default:
				m_sense_key = 0x20; // Invalid command operation code
				enter_status_phase(0x02);
				osd_printf_error("X68K SASI Unsupported cmd=0x%02x unit=%u\n", m_command[0], m_selected_unit);
				break;
			}

			if (m_diag_cmd_log_count < 16)
			{
				++m_diag_cmd_log_count;
				osd_printf_error("X68K SASI #%d: cmd=0x%02x unit=%u lba=%u blks=%u totalBlks=%llu phase=%d st=0x%02x\n",
					m_diag_cmd_log_count, m_command[0], m_selected_unit, diag_lba, diag_blocks,
					static_cast<unsigned long long>(total_blocks), static_cast<int>(m_phase), m_status);
			}
			else if (m_status != 0x00 && !(m_command[0] == SASI_CMD_SEEK && m_sense_key == 0x21) && m_diag_cmd_log_count < 24)
			{
				++m_diag_cmd_log_count;
				osd_printf_error("X68K SASI Err: cmd=0x%02x unit=%u lba=%u blks=%u totalBlks=%llu sense=0x%02x st=0x%02x\n",
					m_command[0], m_selected_unit, diag_lba, diag_blocks,
					static_cast<unsigned long long>(total_blocks), m_sense_key, m_status);
			}
		}
		break;

	case 0x01: // $E96003: SEL deassert (0)
		if (data == 0 && m_phase == sasi_phase::SELECTION)
		{
			m_phase = sasi_phase::COMMAND;
			m_status_port = SASI_STATUS_BSY | SASI_STATUS_CD;
			m_command_byte_count = 0;
			m_command_byte_total = 0;
			update_lines();
			m_req_timer->adjust(attotime::from_nsec(45));
		}
		break;

	case 0x02: // $E96005: SASI bus reset
		device_reset();
		break;

	case 0x03: // $E96007: SEL assert
		// Target 0 responds to selection only when at least one SASI HDD (unit 0 or unit 1) is mounted
		if ((data & 0x01) != 0 && (exists_unit(0) || exists_unit(1)))
		{
			if (m_phase == sasi_phase::BUSFREE)
			{
				m_phase = sasi_phase::SELECTION;
				m_status_port = SASI_STATUS_BSY;
				update_lines();
			}
		}
		break;
	}
}

u8 x68k_hdc_image_device::hdc_r(offs_t offset)
{
	switch (offset)
	{
	case 0x00: // $E96001: SASI data I/O
		if (m_phase == sasi_phase::MESSAGE)
		{
			m_phase = sasi_phase::BUSFREE;
			m_status = 0;
			m_status_port = 0;
			update_lines();
			return 0x00;
		}
		if (m_phase == sasi_phase::STATUS)
		{
			u8 const st = m_status;
			m_phase = sasi_phase::MESSAGE;
			m_status_port |= SASI_STATUS_MSG | SASI_STATUS_IO | SASI_STATUS_CD | SASI_STATUS_BSY;
			m_status_port &= ~SASI_STATUS_REQ;
			update_lines();
			m_req_timer->adjust(attotime::from_nsec(450));
			return st;
		}
		if (m_phase == sasi_phase::READ)
		{
			u8 retval = 0;
			if (m_read_from_buf)
			{
				retval = (m_transfer_byte_count < std::size(m_data_buf)) ? m_data_buf[m_transfer_byte_count] : 0;
			}
			else
			{
				x68k_hdc_image_device *target = unit_device(m_selected_unit);
				if (!target || !target->exists())
				{
					m_sense_key = 0x04;
					enter_status_phase(0x02);
					return 0x00;
				}
				if ((m_transfer_byte_count & 0xffu) == 0)
				{
					std::memset(m_sector_buf, 0, sizeof(m_sector_buf));
					u64 const byte_off = u64(m_cur_lba + (m_transfer_byte_count >> 8)) * 256u;
					target->fseek(byte_off, SEEK_SET);
					target->fread(m_sector_buf, 256);
				}
				retval = m_sector_buf[m_transfer_byte_count & 0xffu];
				m_recent_activity = true;
			}

			m_status_port &= ~SASI_STATUS_REQ;
			update_lines();
			m_transfer_byte_count++;
			if (m_transfer_byte_count >= m_transfer_byte_total)
			{
				enter_status_phase(0x00);
			}
			else
			{
				m_req_timer->adjust(attotime::from_nsec(450));
			}
			return retval;
		}
		return 0x00;

	case 0x01: // $E96003: SASI status
		return m_status_port;

	default:
		return 0xff;
	}
}
