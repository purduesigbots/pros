/**
 * \file devices/controller.c
 *
 * Contains functions for interacting with the V5 Controller.
 *
 * \copyright Copyright (c) 2017-2026, Purdue University ACM SIGBots.
 * All rights reserved.
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#include <stdio.h>
#include <string.h>

#include "kapi.h"
#include "v5_api.h"
#include "vdml/vdml.h"

#define CONTROLLER_MAX_COLS ( 20U )
#define CONTROLLER_MAX_CHARS ( 31U )

// From enum in misc.h
#define NUM_BUTTONS 13

// button_pressed is used for get_digital_new_press and button_released is used for get_digital_new_release
typedef struct __attribute__((__may_alias__)) controller_data {
	bool button_pressed[NUM_BUTTONS];
	bool button_released[NUM_BUTTONS];
} controller_data_s_t;

static controller_data_s_t data[2] = {
        {
                .button_pressed = {false},
                .button_released = {true, true, true, true, true, true, true, true, true, true, true, true, true},
        },
        {
                .button_pressed = {false},
                .button_released = {true, true, true, true, true, true, true, true, true, true, true, true, true},
        }
};

static bool get_button_pressed(int port, int button) {
	return data[port - V5_PORT_CONTROLLER_1].button_pressed[button];
}

static void set_button_pressed(int port, int button, bool state) {
	data[port - V5_PORT_CONTROLLER_1].button_pressed[button] = state;
}

static bool get_button_released(int port, int button) {
	return data[port - V5_PORT_CONTROLLER_1].button_released[button];
}

static void set_button_released(int port, int button, bool state) {
	data[port - V5_PORT_CONTROLLER_1].button_released[button] = state;
}

int32_t controller_get_connection_status(controller_id_e_t id) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	int32_t rtn = vexControllerConnectionStatusGet(id);
	internal_port_mutex_give(port);
	return rtn;
}

int32_t controller_is_connected(controller_id_e_t id) {
	int32_t status = controller_get_connection_status(id);
	if (status == PROS_ERR) return PROS_ERR;
	return status != 0;
}

int32_t controller_get_analog(controller_id_e_t id, controller_analog_e_t channel) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	int32_t rtn = vexControllerGet(id, channel);
	internal_port_mutex_give(port);
	return rtn;
}

int32_t controller_get_battery_capacity(controller_id_e_t id) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	int32_t rtn = vexControllerGet(id, BatteryCapacity);
	internal_port_mutex_give(port);
	return rtn;
}

int32_t controller_get_battery_level(controller_id_e_t id) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	int32_t rtn = vexControllerGet(id, BatteryLevel);
	internal_port_mutex_give(port);
	return rtn;
}

int32_t controller_get_digital(controller_id_e_t id, controller_digital_e_t button) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	// the buttons enum starts at 6, the correct place for the libv5rts
	int32_t rtn = vexControllerGet(id, button);
	internal_port_mutex_give(port);
	return rtn;
}

int32_t controller_get_digital_new_press(controller_id_e_t id, controller_digital_e_t button) {
	int32_t pressed = controller_get_digital(id, button);
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	uint8_t button_num = button - E_CONTROLLER_DIGITAL_L1;

	if (!pressed) {
		set_button_pressed(port, button_num, false);
	}
	if (pressed && !get_button_pressed(port, button_num)) {
		// button is currently pressed and was not detected as being pressed during
		// last check
		set_button_pressed(port, button_num, true);
		internal_port_mutex_give(port);
		return true;
	} else {
		internal_port_mutex_give(port);
		return false;  // button is not pressed or was already detected
	}
}

int32_t controller_get_digital_new_release(controller_id_e_t id, controller_digital_e_t button) {
	int32_t pressed = controller_get_digital(id, button);
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	uint8_t button_num = button - E_CONTROLLER_DIGITAL_L1;

	if (pressed) {
		set_button_released(port, button_num, false);
	}
	if (!pressed && !get_button_released(port, button_num)) {
		// button is currently not pressed and was detected as being pressed during
		// last check
		set_button_released(port, button_num, true);
		internal_port_mutex_give(port);
		return true;
	} else {
		internal_port_mutex_give(port);
		return false;  // button is pressed or was already detected
	}
}

int32_t controller_set_text(controller_id_e_t id, uint8_t line, uint8_t col, const char* str) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	line++;
	if (col >= CONTROLLER_MAX_COLS)
		col = CONTROLLER_MAX_COLS;
	else
		col++;

	char* buf = strndup(str, CONTROLLER_MAX_CHARS + 1);

	uint32_t rtn_val = vexControllerTextSet(id, line, col, buf);
	free(buf);
	internal_port_mutex_give(port);

	if (!rtn_val) {
		errno = EAGAIN;
		return PROS_ERR;
	}
	return 1;
}

int32_t controller_print(controller_id_e_t id, uint8_t line, uint8_t col, const char* fmt, ...) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port)
	line++;
	if (col >= CONTROLLER_MAX_COLS)
		col = CONTROLLER_MAX_COLS;
	else
		col++;

	va_list args;
	va_start(args, fmt);
	char* buf = (char*)malloc(CONTROLLER_MAX_CHARS + 1);
	vsnprintf(buf, CONTROLLER_MAX_CHARS + 1, fmt, args);

	uint32_t rtn_val = vexControllerTextSet(id, line, col, buf);
	free(buf);
	va_end(args);

	internal_port_mutex_give(port);

	if (!rtn_val) {
		errno = EAGAIN;
		return PROS_ERR;
	}
	return 1;
}

int32_t controller_clear_line(controller_id_e_t id, uint8_t line) {
	uint8_t port;
	CONTROLLER_PORT_MUTEX_TAKE(id, port);
	int32_t rtn;
	if (vexSystemVersion() >= 0x1000C38) {
		static char* clear = "";
		rtn = vexControllerTextSet(id, ++line, 1, clear);
	} else {
		static char* clear = "                   ";
		kassert(strlen(clear) == CONTROLLER_MAX_COLS);
		rtn = vexControllerTextSet(id, ++line, 1, clear);
	}
	internal_port_mutex_give(port);
	return rtn;
}

int32_t controller_clear(controller_id_e_t id) {
	if (vexSystemVersion() > 0x01000000) {
		return controller_print(id, -1, 0, "");
	} else {
		for (int i = 0; i < 3; i++) {
			int32_t rtn = controller_clear_line(id, i);
			if (rtn == PROS_ERR) return PROS_ERR;
			if (i != 2) delay(55);
		}
		return 1;
	}
}

int32_t controller_rumble(controller_id_e_t id, const char* rumble_pattern) {
	return controller_set_text(id, 3, 0, rumble_pattern);
}

uint8_t competition_get_status(void) {
	return vexCompetitionStatus();
}

uint8_t competition_is_disabled(void) {
	return (competition_get_status() & COMPETITION_DISABLED) != 0;
}

uint8_t competition_is_connected(void) {
	return (competition_get_status() & COMPETITION_CONNECTED) != 0;
}

uint8_t competition_is_autonomous(void) {
	return (competition_get_status() & COMPETITION_AUTONOMOUS) != 0;
}

uint8_t competition_is_field(void) {
	return ((competition_get_status() & COMPETITION_SYSTEM) != 0) && competition_is_connected();
}

uint8_t competition_is_switch(void) {
	return ((competition_get_status() & COMPETITION_SYSTEM) == 0) && competition_is_connected();
}
