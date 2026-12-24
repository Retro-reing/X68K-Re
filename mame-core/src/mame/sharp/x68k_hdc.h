// license:BSD-3-Clause
// copyright-holders:Barry Rodewald
/*

    X68000 Custom SASI HD controller

*/
#ifndef MAME_SHARP_X68K_HDC_H
#define MAME_SHARP_X68K_HDC_H

#pragma once

#include "imagedev/harddriv.h"


class x68k_hdc_image_device : public harddisk_image_base_device
{
	enum class sasi_phase : u8
	{
		BUSFREE = 0,
		ARBITRATION,
		SELECTION,
		RESELECTION,
		COMMAND,
		DATA,
		STATUS,
		MESSAGE,
		READ,
		WRITE
	};

	// SASI & SxSI-over-SASI commands
	enum sasi_cmd : u8
	{
		SASI_CMD_TEST_UNIT_READY = 0x00,
		SASI_CMD_REZERO_UNIT     = 0x01,
		SASI_CMD_REQUEST_SENSE   = 0x03,
		SASI_CMD_FORMAT_UNIT     = 0x04,
		SASI_CMD_FORMAT_UNIT_06  = 0x06,
		SASI_CMD_READ            = 0x08,
		SASI_CMD_WRITE           = 0x0a,
		SASI_CMD_SEEK            = 0x0b,
		SASI_CMD_INQUIRY         = 0x12,
		SASI_CMD_MODE_SELECT     = 0x15,
		SASI_CMD_RESERVE_UNIT    = 0x16,
		SASI_CMD_RELEASE_UNIT    = 0x17,
		SASI_CMD_MODE_SENSE      = 0x1a,
		SASI_CMD_START_STOP_UNIT = 0x1b,
		SASI_CMD_PREVENT_REMOVAL = 0x1e,
		SASI_CMD_READ_CAPACITY   = 0x25,
		SASI_CMD_READ_10         = 0x28,
		SASI_CMD_WRITE_10        = 0x2a,
		SASI_CMD_SEEK_10         = 0x2b,
		SASI_CMD_VERIFY_10       = 0x2f,
		SASI_CMD_SPECIFY         = 0xc2
	};

	enum sasi_status : u8
	{
		SASI_STATUS_MSG = 1 << 4,   // MSG
		SASI_STATUS_CD = 1 << 3,    // C/D (Command/Data)
		SASI_STATUS_IO = 1 << 2,    // I/O
		SASI_STATUS_BSY = 1 << 1,   // BSY
		SASI_STATUS_REQ = 1 << 0    // REQ
	};

public:
	// construction/destruction
	x68k_hdc_image_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	auto drq_callback() { return m_drq_callback.bind(); }
	auto irq_callback() { return m_irq_callback.bind(); }
	void set_slave(x68k_hdc_image_device *slave) { m_slave = slave; }
	bool exists_unit(int unit) const;
	bool consume_activity();

	// device_image_interface implementation
	virtual const char *file_extensions() const noexcept override { return "hdf,hds"; }
	virtual const char *image_type_name() const noexcept override { return "sasihd"; }
	virtual const char *image_brief_type_name() const noexcept override { return "sasi"; }
	virtual std::pair<std::error_condition, std::string> call_create(int format_type, util::option_resolution *format_options) override;

	void hdc_w(offs_t offset, u8 data);
	u8 hdc_r(offs_t offset);

protected:
	// device_t implementation
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	TIMER_CALLBACK_MEMBER(req_timer_callback);
	x68k_hdc_image_device *unit_device(int unit);
	void update_lines();
	void enter_status_phase(u8 status);

	x68k_hdc_image_device *m_slave = nullptr;
	sasi_phase m_phase{};
	u8 m_status_port = 0;  // read at 0xe96003
	u8 m_status = 0;       // status phase output
	u8 m_command[12]{};
	u8 m_sense_key = 0;
	u32 m_sense_lba = 0;
	u8 m_data_buf[64]{};
	u8 m_sector_buf[256]{};
	u32 m_cur_lba = 0;
	bool m_read_from_buf = false;
	bool m_write_discard = false;
	u8 m_selected_unit = 0;
	u16 m_command_byte_count = 0;
	u16 m_command_byte_total = 0;
	u8 m_current_command = 0;
	u32 m_transfer_byte_count = 0;
	u32 m_transfer_byte_total = 0;
	int m_diag_cmd_log_count = 0;
	bool m_recent_activity = false;
	emu_timer *m_req_timer = nullptr;
	devcb_write_line m_drq_callback;
	devcb_write_line m_irq_callback;
};

// device type definition
DECLARE_DEVICE_TYPE(X68KHDC, x68k_hdc_image_device)

#endif // MAME_SHARP_X68K_HDC_H
