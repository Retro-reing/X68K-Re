// license:BSD-3-Clause
// copyright-holders:Patrick Mackinlay

#include "emu.h"
#include "x68k_mouse.h"

#include <algorithm>

//#define VERBOSE (LOG_GENERAL)
#include "logmacro.h"

enum status_mask : u8
{
	STS_LB = 0x01, // left button (SW-L = bit 0 on Sharp CZ-6BM1; Inside X68000 p.368 Fig.22 had LB/RB swapped)
	STS_RB = 0x02, // right button (SW-R = bit 1)
	STS_OX = 0x10, // x overflow
	STS_UX = 0x20, // x underflow
	STS_OY = 0x40, // y overflow
	STS_UY = 0x80, // y underflow
};

DEFINE_DEVICE_TYPE(X68K_MOUSE, x68k_mouse_device, "x68k_mouse", "Sharp X68000 Mouse")

x68k_mouse_device::x68k_mouse_device(machine_config const &mconfig, char const *tag, device_t *owner, u32 clock)
	: buffered_rs232_device<16>(mconfig, X68K_MOUSE, tag, owner, clock)
	, m_buttons(*this, "BTN")
	, m_x_axis(*this, "X")
	, m_y_axis(*this, "Y")
{
}

void x68k_mouse_device::device_start()
{
	buffered_rs232_device<16>::device_start();

	m_start_timer = timer_alloc(FUNC(x68k_mouse_device::start_packet_cb), this);

	save_item(NAME(m_b));
	save_item(NAME(m_x));
	save_item(NAME(m_y));
	save_item(NAME(m_rts));
	save_item(NAME(m_kbd_msctrl));

	set_data_frame(1, 8, PARITY_NONE, STOP_BITS_2);
	set_tra_rate(4'800);

	transmit_register_reset();

	m_b = 0;
	m_x = 0;
	m_y = 0;
	m_rts = 1;
	m_kbd_msctrl = 1;
}

void x68k_mouse_device::device_reset()
{
	buffered_rs232_device<16>::device_reset();
	set_data_frame(1, 8, PARITY_NONE, STOP_BITS_2);
	set_tra_rate(4'800);
	transmit_register_reset();
	clear_fifo();
	output_rxd(1);
	if (m_start_timer)
		m_start_timer->enable(false);
	m_b = 0;
	m_rts = 1;
	m_kbd_msctrl = 1;
	m_last_poll_time = attotime::zero;
	m_last_move_log_time = attotime::zero;
}

s16 read_axis(ioport_port &port, u16 &old_val)
{
	u16 const new_val = port.read();
	s16 const delta = s16((new_val - old_val) << 4) >> 4;

	old_val = new_val;

	return delta;
}

void x68k_mouse_device::trigger_packet()
{
	// Authentic Sharp CZ-6BM1: falling edge on MSCTRL triggers a 3-byte packet after ~400us MCU response delay.
	// Never truncate an in-flight 3-byte packet if MSCTRL pulses back High early, and de-duplicate dual RTSB + KBD $40 triggers.
	if (!m_start_timer)
		return;
	if (!m_start_timer->enabled() && fifo_empty() && is_transmit_register_empty())
		m_start_timer->adjust(attotime::from_usec(400));
}

TIMER_CALLBACK_MEMBER(x68k_mouse_device::start_packet_cb)
{
	if (!fifo_empty() || !is_transmit_register_empty())
		return;

	u8 status = m_buttons->read();
	s16 const dx = read_axis(*m_x_axis, m_x);
	s16 const dy = read_axis(*m_y_axis, m_y);

	attotime const now = machine().time();
	static int s_mouse_move_log = 0;
	bool const resumed_after_gap = (!m_last_move_log_time.is_zero() && (now - m_last_move_log_time) >= attotime::from_seconds(2));
	if ((dx != 0 || dy != 0) && (s_mouse_move_log < 5 || resumed_after_gap))
	{
		++s_mouse_move_log;
		m_last_move_log_time = now;
		osd_printf_error("X68K Mouse pkt #%d: st=0x%02x dx=%d dy=%d%s\n",
			s_mouse_move_log, status, static_cast<int>(dx), static_cast<int>(dy),
			resumed_after_gap ? " (resumed)" : "");
	}

	if (dy < -128)
		status |= STS_UY;
	if (dy > 127)
		status |= STS_OY;
	if (dx < -128)
		status |= STS_UX;
	if (dx > 127)
		status |= STS_OX;

	transmit_byte(status);
	transmit_byte(s8(std::clamp<s16>(dx, -128, 127)));
	transmit_byte(s8(std::clamp<s16>(dy, -128, 127)));

	m_b = status & (STS_LB | STS_RB);
}

void x68k_mouse_device::input_rts(int state)
{
	int const prev_rts = m_rts;
	m_rts = state ? 1 : 0;
	if (prev_rts && !m_rts)
	{
		attotime const now = machine().time();
		if (!m_last_poll_time.is_zero() && (now - m_last_poll_time) >= attotime::from_seconds(2))
			osd_printf_error("X68K Mouse poll resumed (RTSB) after %.1fs\n", (now - m_last_poll_time).as_double());
		m_last_poll_time = now;
		trigger_packet();
	}
}

void x68k_mouse_device::input_dtr(int state)
{
	int const prev_kbd = m_kbd_msctrl;
	m_kbd_msctrl = state ? 1 : 0;
	if (prev_kbd && !m_kbd_msctrl)
	{
		attotime const now = machine().time();
		if (!m_last_poll_time.is_zero() && (now - m_last_poll_time) >= attotime::from_seconds(2))
			osd_printf_error("X68K Mouse poll resumed (KBD) after %.1fs\n", (now - m_last_poll_time).as_double());
		m_last_poll_time = now;
		trigger_packet();
	}
}

INPUT_PORTS_START(x68k)
	PORT_START("BTN")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_BUTTON1) PORT_CODE(MOUSECODE_BUTTON1)
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_BUTTON2) PORT_CODE(MOUSECODE_BUTTON2)

	PORT_START("X")
	PORT_BIT(0xfff, 0x000, IPT_MOUSE_X) PORT_SENSITIVITY(100) PORT_KEYDELTA(0)

	PORT_START("Y")
	PORT_BIT(0xfff, 0x000, IPT_MOUSE_Y) PORT_SENSITIVITY(100) PORT_KEYDELTA(0)
INPUT_PORTS_END

ioport_constructor x68k_mouse_device::device_input_ports() const
{
	return INPUT_PORTS_NAME(x68k);
}
