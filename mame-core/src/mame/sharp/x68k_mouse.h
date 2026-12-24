// license:BSD-3-Clause
// copyright-holders:Patrick Mackinlay

#ifndef MAME_SHARP_X68K_MOUSE_H
#define MAME_SHARP_X68K_MOUSE_H

#pragma once

#include "bus/rs232/rs232.h"

class x68k_mouse_device : public buffered_rs232_device<16>
{
public:
	x68k_mouse_device(machine_config const &mconfig, char const *tag, device_t *owner, u32 clock = 0);

	virtual void input_rts(int state) override; // Rear mouse port MSCTRL from SCC /RTSB (active low)
	virtual void input_dtr(int state) override; // Keyboard mouse port MSCTRL from Keyboard 0x40/0x41 (active low)

protected:
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual void received_byte(u8 byte) override {}

private:
	TIMER_CALLBACK_MEMBER(start_packet_cb);
	void trigger_packet();

	required_ioport m_buttons;
	required_ioport m_x_axis;
	required_ioport m_y_axis;

	emu_timer *m_start_timer = nullptr;
	u8 m_b = 0;
	u16 m_x = 0;
	u16 m_y = 0;
	int m_rts = 1;
	int m_kbd_msctrl = 1;
	attotime m_last_poll_time = attotime::zero;
	attotime m_last_move_log_time = attotime::zero;
};

DECLARE_DEVICE_TYPE(X68K_MOUSE, x68k_mouse_device)

#endif // MAME_SHARP_X68K_MOUSE_H
