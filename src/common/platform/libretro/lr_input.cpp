/*
** lr_input.cpp
** RetroPad input for the libretro core.
**
** Buttons become GZDoom gamepad key events (KEY_PAD_*), so they are bound
** like any XInput/SDL controller in the engine's controls menu. The analog
** sticks and triggers feed the engine's joystick axes.
*/

#include <cmath>
#include <cstring>

#include "lr_core.h"

#include "c_cvars.h"
#include "d_eventbase.h"
#include "g_input.h"
#include "i_system.h"
#include "keydef.h"
#include "m_joy.h"

CVAR(Bool, use_mouse, true, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)

namespace lr
{
	struct ButtonMap { unsigned retroId; EKeyCodes key; };

	// RetroPad uses SNES naming: B is the bottom face button (Xbox A).
	static const ButtonMap buttonMap[] = {
		{ RETRO_DEVICE_ID_JOYPAD_B,      KEY_PAD_A },
		{ RETRO_DEVICE_ID_JOYPAD_A,      KEY_PAD_B },
		{ RETRO_DEVICE_ID_JOYPAD_Y,      KEY_PAD_X },
		{ RETRO_DEVICE_ID_JOYPAD_X,      KEY_PAD_Y },
		{ RETRO_DEVICE_ID_JOYPAD_UP,     KEY_PAD_DPAD_UP },
		{ RETRO_DEVICE_ID_JOYPAD_DOWN,   KEY_PAD_DPAD_DOWN },
		{ RETRO_DEVICE_ID_JOYPAD_LEFT,   KEY_PAD_DPAD_LEFT },
		{ RETRO_DEVICE_ID_JOYPAD_RIGHT,  KEY_PAD_DPAD_RIGHT },
		{ RETRO_DEVICE_ID_JOYPAD_START,  KEY_PAD_START },
		{ RETRO_DEVICE_ID_JOYPAD_SELECT, KEY_PAD_BACK },
		{ RETRO_DEVICE_ID_JOYPAD_L,      KEY_PAD_LSHOULDER },
		{ RETRO_DEVICE_ID_JOYPAD_R,      KEY_PAD_RSHOULDER },
		{ RETRO_DEVICE_ID_JOYPAD_L2,     KEY_PAD_LTRIGGER },
		{ RETRO_DEVICE_ID_JOYPAD_R2,     KEY_PAD_RTRIGGER },
		{ RETRO_DEVICE_ID_JOYPAD_L3,     KEY_PAD_LTHUMB },
		{ RETRO_DEVICE_ID_JOYPAD_R3,     KEY_PAD_RTHUMB },
	};
	static constexpr int NumButtons = sizeof(buttonMap) / sizeof(buttonMap[0]);

	// Sticks also generate digital "thumb" events so menus can be navigated.
	static const EKeyCodes stickKeys[8] = {
		KEY_PAD_LTHUMB_RIGHT, KEY_PAD_LTHUMB_LEFT, KEY_PAD_LTHUMB_DOWN, KEY_PAD_LTHUMB_UP,
		KEY_PAD_RTHUMB_RIGHT, KEY_PAD_RTHUMB_LEFT, KEY_PAD_RTHUMB_DOWN, KEY_PAD_RTHUMB_UP,
	};

	static bool useBitmask;
	static bool buttonState[NumButtons];
	static bool stickState[8];
	static float axisState[NUM_AXIS_CODES];

	// Input is sampled once per retro_run(), but the engine may run several
	// tics per frame; these hold the latest sample.
	static uint32_t pendingButtons;
	static int16_t pendingAnalog[6];   // LX, LY, RX, RY, L2, R2

	static constexpr float StickDeadZone = 0.2f;
	static constexpr float StickPressThreshold = 0.5f;

	void InitInput()
	{
		useBitmask = environ_cb && environ_cb(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, nullptr);

		static const retro_input_descriptor desc[] = {
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT,   "D-Pad Left" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP,     "D-Pad Up" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN,   "D-Pad Down" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT,  "D-Pad Right" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B,      "Use / Confirm" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A,      "Back" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_X,      "Pad Y" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_Y,      "Pad X" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L,      "Previous Weapon" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R,      "Next Weapon" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L2,     "Alt Fire" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R2,     "Fire" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L3,     "Run" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R3,     "Pad Right Thumb" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START,  "Menu" },
			{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT, "Automap" },
			{ 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,  RETRO_DEVICE_ID_ANALOG_X, "Strafe" },
			{ 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,  RETRO_DEVICE_ID_ANALOG_Y, "Move" },
			{ 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X, "Turn" },
			{ 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y, "Look" },
			{ 0, 0, 0, 0, nullptr },
		};
		if (environ_cb) environ_cb(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, (void*)desc);
	}

	void PollInput()
	{
		if (!input_poll_cb || !input_state_cb) return;
		input_poll_cb();

		uint32_t buttons = 0;
		if (useBitmask)
		{
			buttons = (uint32_t)input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK);
		}
		else
		{
			for (unsigned id = 0; id <= RETRO_DEVICE_ID_JOYPAD_R3; id++)
				if (input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, id)) buttons |= 1u << id;
		}
		pendingButtons = buttons;

		pendingAnalog[0] = input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X);
		pendingAnalog[1] = input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y);
		pendingAnalog[2] = input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X);
		pendingAnalog[3] = input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y);
		pendingAnalog[4] = input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_BUTTON, RETRO_DEVICE_ID_JOYPAD_L2);
		pendingAnalog[5] = input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_BUTTON, RETRO_DEVICE_ID_JOYPAD_R2);
	}

	static float Normalize(int16_t v, float deadzone)
	{
		float f = v / 32767.f;
		if (f > 1.f) f = 1.f;
		if (f < -1.f) f = -1.f;
		if (fabsf(f) < deadzone) return 0.f;
		// Rescale so the output starts at 0 just outside the dead zone.
		return (f - copysignf(deadzone, f)) / (1.f - deadzone);
	}

	static void PostKey(bool down, EKeyCodes key)
	{
		event_t ev = {};
		ev.type = down ? EV_KeyDown : EV_KeyUp;
		ev.data1 = (int16_t)key;
		D_PostEvent(&ev);
	}

	static void ProcessPendingInput()
	{
		for (int i = 0; i < NumButtons; i++)
		{
			bool down = (pendingButtons >> buttonMap[i].retroId) & 1;
			if (down != buttonState[i])
			{
				buttonState[i] = down;
				PostKey(down, buttonMap[i].key);
			}
		}

		float lx = Normalize(pendingAnalog[0], StickDeadZone);
		float ly = Normalize(pendingAnalog[1], StickDeadZone);
		float rx = Normalize(pendingAnalog[2], StickDeadZone);
		float ry = Normalize(pendingAnalog[3], StickDeadZone);

		const float dirs[8] = {
			lx > 0 ? lx : 0, lx < 0 ? -lx : 0, ly > 0 ? ly : 0, ly < 0 ? -ly : 0,
			rx > 0 ? rx : 0, rx < 0 ? -rx : 0, ry > 0 ? ry : 0, ry < 0 ? -ry : 0,
		};
		for (int i = 0; i < 8; i++)
		{
			bool down = dirs[i] > StickPressThreshold;
			if (down != stickState[i])
			{
				stickState[i] = down;
				PostKey(down, stickKeys[i]);
			}
		}

		memset(axisState, 0, sizeof(axisState));
		axisState[AXIS_CODE_PAD_LTHUMB_RIGHT] = dirs[0];
		axisState[AXIS_CODE_PAD_LTHUMB_LEFT]  = dirs[1];
		axisState[AXIS_CODE_PAD_LTHUMB_DOWN]  = dirs[2];
		axisState[AXIS_CODE_PAD_LTHUMB_UP]    = dirs[3];
		axisState[AXIS_CODE_PAD_RTHUMB_RIGHT] = dirs[4];
		axisState[AXIS_CODE_PAD_RTHUMB_LEFT]  = dirs[5];
		axisState[AXIS_CODE_PAD_RTHUMB_DOWN]  = dirs[6];
		axisState[AXIS_CODE_PAD_RTHUMB_UP]    = dirs[7];
		axisState[AXIS_CODE_PAD_LTRIGGER] = pendingAnalog[4] / 32767.f;
		axisState[AXIS_CODE_PAD_RTRIGGER] = pendingAnalog[5] / 32767.f;
	}
}

//==========================================================================
//
// Engine input interface
//
//==========================================================================

void I_GetEvent()
{
	lr::ProcessPendingInput();
}

void I_StartTic()
{
	I_GetEvent();
}

void I_StartFrame()
{
}

void I_SetMouseCapture() {}
void I_ReleaseMouseCapture() {}

void I_PutInClipboard(const char *str) {}
FString I_GetFromClipboard(bool use_primary_selection) { return ""; }

// Joysticks: the RetroPad is reported through I_GetAxes and key events, so
// no configurable joystick devices are exposed to the menu yet.
void I_StartupJoysticks() {}
void I_ShutdownInput() {}
void I_GetJoysticks(TArray<IJoystickConfig *> &sticks) { sticks.Clear(); }

void I_GetAxes(float axes[NUM_AXIS_CODES])
{
	for (int i = 0; i < NUM_AXIS_CODES; i++) axes[i] = lr::axisState[i];
}

void I_Rumble(double high_freq, double low_freq, double left_trig, double right_trig)
{
	// TODO: RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE
}

IJoystickConfig *I_UpdateDeviceList() { return nullptr; }
