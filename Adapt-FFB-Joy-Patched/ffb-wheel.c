/*
	Copyright 2013  Saku Kekkonen

	Permission is hereby granted, free of charge, to any person obtaining
	a copy of this software and associated documentation files (the
	"Software"), to deal in the Software without restriction, including
	without limitation the rights to use, copy, modify, merge, publish,
	distribute, sublicense, and/or sell copies of the Software, and to
	permit persons to whom the Software is furnished to do so, subject to
	the following conditions:

	The above copyright notice and this permission notice shall be included
	in all copies or substantial portions of the Software.

	THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
	EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
	MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
	IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
	CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
	TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
	SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

#include "ffb-wheel.h"

#include <LUFA/Drivers/Board/LEDs.h>
#include <util/delay.h>

uint8_t FfbwheelUsbToMidiEffectType(uint8_t usb_effect_type)
{
	const uint8_t usbToMidiEffectType[] = {
		0x06,	// Constant, 
		0x05, 	// Ramp
		0x03, 	// Square
		0x02, 	// Sine
		0x04,	// Triangle
		0x05,	// SawtoothDown
		0x05,	// SawtoothUp
		0x08,	// Spring
		0x09,	// Damper
		0x0a,	// Inertia
		0x0b,	// Friction
		0x00 	// Custom ?
	};
	
	if (usb_effect_type >= sizeof(usbToMidiEffectType))
		return 0;
		
	return usbToMidiEffectType[usb_effect_type];
}

uint8_t FfbwheelEffectMemFull(uint8_t new_midi_type)
{
	(void)new_midi_type;
	return 0; //Supported quantities of each effect not yet known
}

/**
 * Initialize wheel for FF. Releases spring effect.
 *
 * Force Editor with Windows XP and gameport sends 
 * X1 pulse groups during initialization, but
 * those are not needed for enabling FF.
 */
void FfbwheelEnableInterrupts(void)
	{
	
	const uint8_t startupFfbWheelData_0[] = {
		0xf3, 0x1d
	};
	
	const uint8_t startupFfbWheelData_1[] = {
		0xf1 ,0x0e ,0x43 ,0x01 ,0x00 ,0x7d,
		0xf1 ,0x7e ,0x04 ,0x01 ,0x3e ,0x4e,
		0xf1 ,0x1c ,0x45 ,0x01 ,0x3e ,0x2f,
		0xf1 ,0x0b ,0x46 ,0x01 ,0x7d ,0x00,
	};
	
    WaitMs(100);

	FfbSendData(startupFfbWheelData_0, sizeof(startupFfbWheelData_0));
	FfbSendData(startupFfbWheelData_1, sizeof(startupFfbWheelData_1));
	FfbwheelDeviceControl(USB_DCTRL_RESET); // Leave auto centre on
	
	WaitMs(100);
	}

uint8_t FfbwheelDeviceControl(uint8_t usb_control)
{
	/* SideWinder Wheel F3 device-control commands, documented and tested
	 * by the wheel-specific firmware work in adapt-ffb-joy discussion #54.
	 * The wheel command checksum is included in the second byte:
	 *   enable=2e, disable=3f, stop-all=6a, reset=1d,
	 *   pause=48, continue=59.
	 */
	static const uint8_t commandByControl[] = {
		0x00, /* no USB_DCTRL value 0 */
		0x2e, /* USB_DCTRL_ACTUATORS_ENABLE */
		0x3f, /* USB_DCTRL_ACTUATORS_DISABLE */
		0x6a, /* USB_DCTRL_STOPALL */
		0x1d, /* USB_DCTRL_RESET */
		0x48, /* USB_DCTRL_PAUSE */
		0x59  /* USB_DCTRL_CONTINUE */
	};
	uint8_t command[2] = {0xf3, 0x00};

	if (usb_control < USB_DCTRL_ACTUATORS_ENABLE ||
		usb_control > USB_DCTRL_CONTINUE)
		return 0;

	command[1] = commandByControl[usb_control];
	FfbSendData(command, sizeof(command));
	return 1;
}

const uint8_t* FfbwheelGetSysExHeader(uint8_t* hdr_len)
{
	static const uint8_t header[] = {0xf0, 0x00, 0x01, 0x0a, 0x15};
	*hdr_len = sizeof(header);
	return header;
}

// effect operations ---------------------------------------------------------

static void FfbwheelSendEffectOper(uint8_t effectId, uint8_t operation)
{
	cmd_f2_t op;
	
	op.cmd = 0xf2;
	op.effect_id = effectId;
	op.operation_and_checksum = (uint8_t)(operation << 4);
	
	uint8_t sum = 0xf ^ 0x2 ^ (op.operation_and_checksum >> 4)
			^ (op.effect_id >> 4) ^ (op.effect_id & 0x0f);
			
	op.operation_and_checksum &= 0xf0;
	op.operation_and_checksum |= sum;
	
	FfbSendData((const uint8_t*)&op, sizeof(op));
}

void FfbwheelStartEffect(uint8_t effectId)
{
	FfbwheelSendEffectOper(effectId, 2);
}

void FfbwheelStopEffect(uint8_t effectId)
{
	FfbwheelSendEffectOper(effectId, 3);
}

void FfbwheelFreeEffect(uint8_t effectId)
{
	FfbwheelSendEffectOper(effectId, 1);
}

// modify operations ---------------------------------------------------------

void FfbwheelSendModify(uint8_t effectId, uint8_t address, uint16_t value)
{
	/* Build the six-byte F1 packet explicitly.  This avoids depending on
	 * compiler struct packing for the two 7-bit value bytes. */
	uint8_t op[6];
	uint16_t sum;
	uint8_t defaultFlag;

	/* Wheel F1 messages carry 7-bit data bytes.  The 0x40 bit in the
	 * attribute byte is checksum-dependent: set it when the sum of the
	 * command, address, effect ID and value bytes is >256 and <=384.
	 * The flag itself is excluded from that sum. */
	value &= 0x3fff;
	sum = 0xf1U + (address & 0x3fU) + (effectId & 0x7fU)
		+ (value & 0x7fU) + ((value >> 7) & 0x7fU);
	defaultFlag = ((sum > 256U) && (sum <= 384U)) ? 0x40 : 0x00;

	op[0] = 0xf1;
	op[1] = (uint8_t)((0x80U - sum) & 0x7fU);
	op[2] = (uint8_t)(defaultFlag | (address & 0x3fU));
	op[3] = effectId & 0x7fU;
	op[4] = (uint8_t)(value & 0x7fU);
	op[5] = (uint8_t)((value >> 7) & 0x7fU);

	FfbSendData(op, sizeof(op));
}

void FfbwheelModifyDuration(uint8_t effectState, uint16_t* midi_data_param, uint8_t effectId, uint16_t duration)
{
	//FfbwheelSendModify(effectId, 0x00, duration);
	FfbSetParamMidi_14bit(effectState, midi_data_param, effectId, 0x00, duration); // CHANGED FOR COMPATIBILITY - NOT TESTED FOR WHEEL
}

void FfbwheelModifyDeviceGain(uint8_t gain)
{
	/* USB PID gain is 0..255; the wheel's F1 device-gain value is 0..127. */
	FfbwheelSendModify(0x00, 0x00, (uint16_t)(gain >> 1));
}


static uint8_t FfbwheelScalePeriodicMagnitude(uint8_t magnitude, uint8_t gain)
{
	uint32_t scaled = (uint32_t)magnitude * gain * 127UL;
	return (uint8_t)((scaled + 32512UL) / 65025UL);
}

/*
 * The USB PID phase byte spans one complete revolution (0..255).  The
 * SideWinder Wheel represents periodic X-offset as signed 14-bit, with
 * -8192 at phase zero and +8191 just below a full revolution.  This makes
 * the wheel's documented F0 default X-offset bytes 00 40 correspond to
 * phase 0.  F1 uses the numeric 14-bit value; F0 stores the two 7-bit MIDI
 * data bytes in the little-endian struct field.
 */
static uint16_t FfbwheelPhaseToMidi14(uint8_t phase)
{
	/* Equivalent to (phase * 64) - 8192, wrapped into signed-14-bit
	 * representation.  Use unsigned arithmetic to avoid AVR int-width
	 * and signed-overflow pitfalls. */
	return (uint16_t)((((uint16_t)phase << 6) + 0x2000U) & 0x3fffU);
}

static uint16_t FfbwheelPhaseToF0Bytes(uint16_t phase14)
{
	return (uint16_t)((phase14 & 0x007fU) |
		(((phase14 >> 7) & 0x007fU) << 8));
}

static uint16_t FfbwheelPackF0Midi14(uint16_t value)
{
	return (uint16_t)((value & 0x007fU) |
		(((value >> 7) & 0x007fU) << 8));
}

static uint16_t FfbwheelUnpackF0Midi14(uint16_t packed)
{
	return (uint16_t)((packed & 0x007fU) |
		(((packed >> 8) & 0x007fU) << 7));
}

/*
 * The wheel protocol documents envelope x1/x2 coordinates as 0..1000.
 * Their exact physical time unit is not specified in the reverse-engineered
 * notes, so finite attack/fade times are normalized across the effect's
 * duration. This mapping is isolated here for hardware validation/tuning.
 *
 * The 27-byte effect data buffer has unused tail space after every wheel F0
 * payload (the largest wheel payload is cmd_f0_wave_t). Store the raw USB
 * times there so Set Effect duration changes can recompute x1/x2 without
 * consuming more of the shared report cache. These byte offsets are outside
 * the serialized F0 payload and do not depend on C struct member packing.
 */
#define WHEEL_ENV_X_MAX          1000U
#define WHEEL_ENV_FLAG_VALID     0x01U
#define WHEEL_ENV_FLAG_ATTACK    0x02U
#define WHEEL_ENV_FLAG_FADE      0x04U
#define WHEEL_ENV_SHARE_ATTACK   7U
#define WHEEL_ENV_SHARE_FADE     8U
#define WHEEL_ENV_SHARE_FLAGS    9U
#define WHEEL_ENV_SHARE_DUR_L    10U
#define WHEEL_ENV_SHARE_DUR_H    11U
#define WHEEL_ENV_DATA_ATTACK_L  23U
#define WHEEL_ENV_DATA_ATTACK_H  24U
#define WHEEL_ENV_DATA_FADE_L    25U
#define WHEEL_ENV_DATA_FADE_H    26U

typedef char FfbwheelEnvelopeCacheFits[
	(sizeof(cmd_f0_wave_t) <= WHEEL_ENV_DATA_ATTACK_L) ? 1 : -1];
typedef char FfbwheelConstantEnvelopeCacheFits[
	(sizeof(cmd_f0_constant_force_t) <= WHEEL_ENV_DATA_ATTACK_L) ? 1 : -1];
typedef char FfbwheelFrictionEnvelopeCacheFits[
	(sizeof(cmd_f0_friction_t) <= WHEEL_ENV_DATA_ATTACK_L) ? 1 : -1];

typedef char FfbwheelEnvelopeCacheBufferFits[
	(MAX_MIDI_MSG_LEN > WHEEL_ENV_DATA_FADE_H) ? 1 : -1];

static uint16_t FfbwheelEnvelopePosition(uint16_t time_ms, uint16_t duration_ms)
{
	if (time_ms == 0)
		return 0;

	/* Infinite effects have no finite end to fade from. For their attack,
	 * use the wheel's documented 0..1000 coordinate as a clamped time value. */
	if (duration_ms == USB_DURATION_INFINITE || duration_ms == 0)
		return (time_ms > WHEEL_ENV_X_MAX) ? WHEEL_ENV_X_MAX : time_ms;

	if (time_ms >= duration_ms)
		return WHEEL_ENV_X_MAX;

	return (uint16_t)((((uint32_t)time_ms * WHEEL_ENV_X_MAX) +
		(duration_ms / 2U)) / duration_ms);
}

static void FfbwheelSetEnvelopeParam7(
	volatile TEffectState* effect, uint8_t effectId, uint8_t address,
	volatile uint8_t* field, uint8_t value)
{
	if (*field == value)
		return;

	*field = value;
	if (effect->state & MEffectState_SentToJoystick)
		FfbwheelSendModify(effectId, address, value);
}

static void FfbwheelSetEnvelopeParam14(
	volatile TEffectState* effect, uint8_t effectId, uint8_t address,
	volatile uint16_t* field, uint16_t value)
{
	uint16_t packed = FfbwheelPackF0Midi14(value);
	if (*field == packed)
		return;

	*field = packed;
	if (effect->state & MEffectState_SentToJoystick)
		FfbwheelSendModify(effectId, address, value);
}

/*
 * Update x1/x2 in an order that never temporarily violates x1 < x2.
 * The wheel notes specifically warn that changing one endpoint past the
 * other can cause the firmware to clamp/adjust the paired endpoint.
 */
static void FfbwheelSetEnvelopePositions(
	volatile TEffectState* effect, uint8_t effectId,
	volatile uint16_t* x1Field, uint8_t x1Address,
	volatile uint16_t* x2Field, uint8_t x2Address,
	uint16_t x1, uint16_t x2)
{
	uint16_t oldX1 = FfbwheelUnpackF0Midi14(*x1Field);
	uint16_t oldX2 = FfbwheelUnpackF0Midi14(*x2Field);

	if (effect->state & MEffectState_SentToJoystick) {
		if (x1 >= oldX2) {
			/* Move the end right before moving the start right. */
			FfbwheelSetEnvelopeParam14(effect, effectId, x2Address, x2Field, x2);
			FfbwheelSetEnvelopeParam14(effect, effectId, x1Address, x1Field, x1);
		} else if (x2 <= oldX1) {
			/* Move the start left before moving the end left. */
			FfbwheelSetEnvelopeParam14(effect, effectId, x1Address, x1Field, x1);
			FfbwheelSetEnvelopeParam14(effect, effectId, x2Address, x2Field, x2);
		} else {
			FfbwheelSetEnvelopeParam14(effect, effectId, x1Address, x1Field, x1);
			FfbwheelSetEnvelopeParam14(effect, effectId, x2Address, x2Field, x2);
		}
	} else {
		FfbwheelSetEnvelopeParam14(effect, effectId, x1Address, x1Field, x1);
		FfbwheelSetEnvelopeParam14(effect, effectId, x2Address, x2Field, x2);
	}
}

static uint16_t FfbwheelGetCachedEnvelopeTime(
	volatile TEffectState* effect, uint8_t lowIndex)
{
	return (uint16_t)effect->data[lowIndex] |
		((uint16_t)effect->data[lowIndex + 1U] << 8);
}

static void FfbwheelApplyEnvelopeLevels(uint8_t effectId, volatile TEffectState* effect)
{
	volatile cmd_f0_common_t* common = (volatile cmd_f0_common_t*)effect->data;
	uint8_t midiType = common->effect_type;
	uint8_t flags = effect->share_data[WHEEL_ENV_SHARE_FLAGS];
	uint8_t effectGain = effect->share_data[0];
	uint8_t attackLevel;
	uint8_t fadeLevel;

	if (!(flags & WHEEL_ENV_FLAG_VALID))
		return;

	/* Envelope levels are independent wheel endpoints. Scale active attack
	 * and fade levels by effect gain so an envelope cannot bypass that gain.
	 * With no segment enabled, 0x7f is the neutral full-level endpoint. */
	attackLevel = (flags & WHEEL_ENV_FLAG_ATTACK) ?
		FfbwheelScalePeriodicMagnitude(effect->share_data[WHEEL_ENV_SHARE_ATTACK], effectGain) : 0x7f;
	fadeLevel = (flags & WHEEL_ENV_FLAG_FADE) ?
		FfbwheelScalePeriodicMagnitude(effect->share_data[WHEEL_ENV_SHARE_FADE], effectGain) : 0x7f;

	if (midiType >= 0x02 && midiType <= 0x05) {
		volatile cmd_f0_wave_t* wave = (volatile cmd_f0_wave_t*)effect->data;
		FfbwheelSetEnvelopeParam7(effect, effectId, 0x05, &wave->e_y1, attackLevel);
		FfbwheelSetEnvelopeParam7(effect, effectId, 0x09, &wave->e_y2, fadeLevel);
	} else if (midiType == 0x06) {
		volatile cmd_f0_constant_force_t* constant =
			(volatile cmd_f0_constant_force_t*)effect->data;
		FfbwheelSetEnvelopeParam7(effect, effectId, 0x04, &constant->e_y1, attackLevel);
		FfbwheelSetEnvelopeParam7(effect, effectId, 0x08, &constant->e_y2, fadeLevel);
	}
}

/* Recompute the wheel envelope from cached USB times and current duration. */
static void FfbwheelUpdateEnvelope(uint8_t effectId, volatile TEffectState* effect)
{
	volatile cmd_f0_common_t* common = (volatile cmd_f0_common_t*)effect->data;
	uint8_t midiType = common->effect_type;
	uint8_t flags = effect->share_data[WHEEL_ENV_SHARE_FLAGS];
	uint16_t duration = (uint16_t)effect->share_data[WHEEL_ENV_SHARE_DUR_L] |
		((uint16_t)effect->share_data[WHEEL_ENV_SHARE_DUR_H] << 8);
	uint16_t attackTime = FfbwheelGetCachedEnvelopeTime(effect, WHEEL_ENV_DATA_ATTACK_L);
	uint16_t fadeTime = FfbwheelGetCachedEnvelopeTime(effect, WHEEL_ENV_DATA_FADE_L);
	uint16_t x1 = (flags & WHEEL_ENV_FLAG_ATTACK) ?
		FfbwheelEnvelopePosition(attackTime, duration) : 0;
	uint16_t x2 = WHEEL_ENV_X_MAX;
	uint16_t fadeStart;

	if ((flags & WHEEL_ENV_FLAG_FADE) &&
		duration != USB_DURATION_INFINITE && duration != 0) {
		fadeStart = (fadeTime >= duration) ? 0 : (uint16_t)(duration - fadeTime);
		x2 = FfbwheelEnvelopePosition(fadeStart, duration);
	}

	/* The wheel requires x1 < x2. Preserve at least one unit of sustain if
	 * the host asks for overlapping attack and fade windows. */
	if (x1 >= x2) {
		if (x2 == 0) {
			x1 = 0;
			x2 = 1;
		} else {
			x1 = (uint16_t)(x2 - 1U);
		}
	}

	if (midiType >= 0x02 && midiType <= 0x05) {
		volatile cmd_f0_wave_t* wave = (volatile cmd_f0_wave_t*)effect->data;
		FfbwheelSetEnvelopePositions(effect, effectId,
			&wave->e_x1, 0x06, &wave->e_x2, 0x08, x1, x2);
	} else if (midiType == 0x06) {
		volatile cmd_f0_constant_force_t* constant =
			(volatile cmd_f0_constant_force_t*)effect->data;
		FfbwheelSetEnvelopePositions(effect, effectId,
			&constant->e_x1, 0x05, &constant->e_x2, 0x07, x1, x2);
	}

	FfbwheelApplyEnvelopeLevels(effectId, effect);
}

void FfbwheelSetEnvelope(
	USB_FFBReport_SetEnvelope_Output_Data_t* data,
	volatile TEffectState* effect)
{
	uint8_t flags = WHEEL_ENV_FLAG_VALID;

	if (data->attackTime != 0)
		flags |= WHEEL_ENV_FLAG_ATTACK;
	if (data->fadeTime != 0 && data->fadeTime != USB_DURATION_INFINITE)
		flags |= WHEEL_ENV_FLAG_FADE;

	/* Cache original USB values. SetEffect can arrive again with a new
	 * duration/gain, and must be able to recalculate the same envelope. */
	effect->share_data[WHEEL_ENV_SHARE_ATTACK] = data->attackLevel;
	effect->share_data[WHEEL_ENV_SHARE_FADE] = data->fadeLevel;
	effect->share_data[WHEEL_ENV_SHARE_FLAGS] = flags;
	effect->data[WHEEL_ENV_DATA_ATTACK_L] = (uint8_t)data->attackTime;
	effect->data[WHEEL_ENV_DATA_ATTACK_H] = (uint8_t)(data->attackTime >> 8);
	effect->data[WHEEL_ENV_DATA_FADE_L] = (uint8_t)data->fadeTime;
	effect->data[WHEEL_ENV_DATA_FADE_H] = (uint8_t)(data->fadeTime >> 8);

	FfbwheelUpdateEnvelope(data->effectBlockIndex, effect);
}

void FfbwheelSetCondition(
	USB_FFBReport_SetCondition_Output_Data_t* data,
	volatile TEffectState* effect)
{
	(void)data;
	(void)effect;
}

void FfbwheelSetPeriodic(
	USB_FFBReport_SetPeriodic_Output_Data_t* data,
	volatile TEffectState* effect)
{
	/*
	 * Sidewinder Wheel F1 attributes (from the project's wheel protocol
	 * notes):
	 *   0x04 = periodic X offset (signed 14-bit; mapped from USB phase)
	 *   0x07 = periodic amplitude (7-bit)
	 *   0x0A = period in 1/Hz units (milliseconds for a PID period)
	 *   0x0B = periodic Y offset (7-bit, 0..125)
	 *
	 * The USB PID magnitude and effect gain are each 0..255.  The wheel
	 * accepts a 0..127 amplitude, so combine both gains before conversion.
	 * share_data[0] is populated by FfbwheelSetEffect().
	 */
	uint8_t eid = data->effectBlockIndex;
	uint8_t effectGain = effect->share_data[0];
	volatile cmd_f0_wave_t* midi_data = (volatile cmd_f0_wave_t*)effect->data;
	uint16_t period;
	uint16_t cachedPeriod;
	uint16_t offsetShifted;
	uint16_t midiPhase;
	uint16_t packedPhase;
	uint8_t midiMagnitude;
	uint8_t midiOffset;
	uint8_t* packedPeriod;

	/* Remember the unscaled USB value so a later Set Effect gain update can
	 * recompute the wheel amplitude without needing another Set Periodic. */
	effect->share_data[1] = data->magnitude;
	effect->share_data[4] = 1; /* A periodic report has populated the raw magnitude. */
	midiMagnitude = FfbwheelScalePeriodicMagnitude(data->magnitude, effectGain);

	/* Map signed USB offset (-128..127) to wheel offset (0..125). */
	offsetShifted = (uint16_t)((int16_t)data->offset + 128);
	midiOffset = (uint8_t)((offsetShifted * 125U) / 255U);

	/* The wheel stores periodic period in the documented 0..1000 range.
	 * A USB period of zero means "use the effect default". The F0 wave
	 * template encodes its default 500 ms period as two 7-bit bytes.
	 * F1, by contrast, takes the numeric period, so keep a separate cache. */
	period = data->period;
	if (period == 0)
		period = 500;
	if (period > 1000)
		period = 1000;

	FfbSetParamMidi_7bit(effect->state, &midi_data->p_amplitude, eid,
		0x07, midiMagnitude);
	FfbSetParamMidi_7bit(effect->state, &midi_data->p_y_offset, eid,
		0x0b, midiOffset);

	/* USB phase 0..255 maps to the wheel's signed 14-bit X-offset
	 * (F1 attribute 0x04).  share_data[5] caches the USB phase and
	 * share_data[6] marks the cache valid. */
	midiPhase = FfbwheelPhaseToMidi14(data->phase);
	packedPhase = FfbwheelPhaseToF0Bytes(midiPhase);
	if (!effect->share_data[6] || effect->share_data[5] != data->phase)
	{
		effect->share_data[5] = data->phase;
		effect->share_data[6] = 1;
		if (effect->state & MEffectState_SentToJoystick)
			FfbwheelSendModify(eid, 0x04, midiPhase);
		else
			midi_data->p_x_offset = packedPhase;
	}

	cachedPeriod = (uint16_t)effect->share_data[2] |
		((uint16_t)effect->share_data[3] << 8);
	if (cachedPeriod != period)
	{
		effect->share_data[2] = (uint8_t)period;
		effect->share_data[3] = (uint8_t)(period >> 8);
		if (effect->state & MEffectState_SentToJoystick)
			FfbwheelSendModify(eid, 0x0a, period);
		else
		{
			/* F0 is a raw MIDI SysEx image: each period byte is 7-bit. */
			packedPeriod = (uint8_t*)&midi_data->p_t;
			packedPeriod[0] = (uint8_t)(period & 0x7f);
			packedPeriod[1] = (uint8_t)((period >> 7) & 0x7f);
		}
	}
}

void FfbwheelSetConstantForce(
	USB_FFBReport_SetConstantForce_Output_Data_t* data,
	volatile TEffectState* effect)
{
	(void)data;
	(void)effect;
}

void FfbwheelSetRampForce(
	USB_FFBReport_SetRampForce_Output_Data_t* data,
	volatile TEffectState* e)
{
	(void)data;
	(void)e;
}

int FfbwheelSetEffect(
	USB_FFBReport_SetEffect_Output_Data_t *data,
	volatile TEffectState* e)
{
	/*
	USB effect data:
		uint8_t	reportId;	// =1
		uint8_t	effectBlockIndex;	// 1..40
		uint8_t	effectType;	// 1..12 (effect usages: 26,27,30,31,32,33,34,40,41,42,43,28)
		uint16_t	duration; // 0..32767 ms
		uint16_t	triggerRepeatInterval; // 0..32767 ms
		uint16_t	samplePeriod;	// 0..32767 ms
		uint8_t	gain;	// 0..255	 (physical 0..10000)
		uint8_t	triggerButton;	// button ID (0..8)
		uint8_t	enableAxis; // bits: 0=X, 1=Y, 2=DirectionEnable
		uint8_t	directionX;	// angle (0=0 .. 180=0..360deg)
		uint8_t	directionY;	// angle (0=0 .. 180=0..360deg)
	*/
   
	uint8_t midi_data_len = 0;

	/* Set Effect is received before the effect's type-specific reports. */
	e->share_data[0] = data->gain;
	e->share_data[WHEEL_ENV_SHARE_DUR_L] = (uint8_t)data->duration;
	e->share_data[WHEEL_ENV_SHARE_DUR_H] = (uint8_t)(data->duration >> 8);

	/* Duration/gain changes can alter the normalized envelope coordinates
	 * and endpoint levels; recompute from the cached host envelope report. */
	if (e->share_data[WHEEL_ENV_SHARE_FLAGS] & WHEEL_ENV_FLAG_VALID)
		FfbwheelUpdateEnvelope(data->effectBlockIndex, e);

	/* For an already-loaded periodic effect, apply a changed effect gain
	 * immediately using the most recently received USB magnitude. */
	if ((e->state & MEffectState_SentToJoystick) && e->share_data[4] &&
		(data->effectType == USB_EFFECT_SQUARE ||
		 data->effectType == USB_EFFECT_SINE ||
		 data->effectType == USB_EFFECT_TRIANGLE ||
		 data->effectType == USB_EFFECT_SAWTOOTHDOWN ||
		 data->effectType == USB_EFFECT_SAWTOOTHUP))
	{
		volatile cmd_f0_wave_t* wave = (volatile cmd_f0_wave_t*)e->data;
		uint8_t amplitude = FfbwheelScalePeriodicMagnitude(e->share_data[1], data->gain);
		if (wave->p_amplitude != amplitude)
		{
			wave->p_amplitude = amplitude;
			FfbwheelSendModify(data->effectBlockIndex, 0x07, amplitude);
		}
	}
   
	switch (data->effectType)
	{
	case USB_EFFECT_SQUARE:
	case USB_EFFECT_SINE:
	case USB_EFFECT_TRIANGLE:
	case USB_EFFECT_SAWTOOTHDOWN:
	case USB_EFFECT_SAWTOOTHUP:
	case USB_EFFECT_RAMP:
	{
		midi_data_len = sizeof(cmd_f0_wave_t);
	}
	break;
	
	case USB_EFFECT_CONSTANT:
	{
		midi_data_len = sizeof(cmd_f0_constant_force_t);
	}
	break;

	case USB_EFFECT_SPRING:
	case USB_EFFECT_DAMPER:
	case USB_EFFECT_INERTIA:
	
	case USB_EFFECT_FRICTION:
	{
		midi_data_len = sizeof(cmd_f0_friction_t);
	}
	break;
	
	case USB_EFFECT_CUSTOM:
	default:
	{
	}
	break;
	}

	return midi_data_len;
}

void FfbwheelCreateNewEffect(
	USB_FFBReport_CreateNewEffect_Feature_Data_t* data,
	volatile TEffectState* effect)
{
	cmd_f0_common_t* c = (cmd_f0_common_t*)&effect->data;
	/* USB PID's default effect gain is full scale until Set Effect arrives. */
	effect->share_data[0] = 0xff;
	effect->share_data[1] = 0x00;
	effect->share_data[4] = 0x00; /* No Set Periodic report received yet. */
	effect->share_data[5] = 0x00; /* USB phase 0 matches the F0 default. */
	effect->share_data[6] = 0x01; /* Phase cache is valid. */
	/* Native numeric cache for the F0 template's encoded 500 ms period. */
	effect->share_data[2] = 0xf4;
	effect->share_data[3] = 0x01;
	/* Envelope cache: disabled until the host supplies Set Envelope. */
	effect->share_data[WHEEL_ENV_SHARE_ATTACK] = 0xff;
	effect->share_data[WHEEL_ENV_SHARE_FADE] = 0xff;
	effect->share_data[WHEEL_ENV_SHARE_FLAGS] = 0;
	effect->share_data[WHEEL_ENV_SHARE_DUR_L] = 0xff;
	effect->share_data[WHEEL_ENV_SHARE_DUR_H] = 0xff;
	effect->data[WHEEL_ENV_DATA_ATTACK_L] = 0;
	effect->data[WHEEL_ENV_DATA_ATTACK_H] = 0;
	effect->data[WHEEL_ENV_DATA_FADE_L] = 0;
	effect->data[WHEEL_ENV_DATA_FADE_H] = 0;
	c->command = 0x20; // always 0x20
	c->unknown = 0x7f; // always 0x7f
	c->direction = 0x00; // 0 for effect not using direction

		/* ramp   f0 00 01 0a 15 20 05 7f 6e 1e 40 7f 00 00 7f 00 00 7f 6e 1e 7f 6e 1e 3e  3e f7 */
	/* damper f0 00 01 0a 15 20 09 7f 6e 1e 00 00 7d 3e 3f 3e 3f 7d 00  58 f7 */
	/* spring f0 00 01 0a 15 20 08 7f 6e 1e 00 00 7d 3e 4e 3e 2f 7d 00  5a f7 */
	
	/*
	 
	effect command for waveforms

   xx 			effect type (sine=2, square=3, triangle=4, sawtooth=5)
   7f			always 7f
   xx xx		duration
   xx 		        direction (angle*128/360)
   ??			precise direction indicator ? 7f=precise, 7d=not
   00 40		periodic x-offset, default 00 40
   7f			envelope y1, default 7f
   00 00		envelope x1, default 00 00
   7f			periodic amplitude
   65 12		envelope x2
   7f			envelope y2
   74 03		periodic x-hz
   3e			periodic y-offset
   */
	

	
	switch (data->effectType)
	{
	case USB_EFFECT_SQUARE:
	case USB_EFFECT_SINE:
	case USB_EFFECT_TRIANGLE:
	case USB_EFFECT_SAWTOOTHDOWN:
	case USB_EFFECT_SAWTOOTHUP:
	case USB_EFFECT_RAMP:
	{
		cmd_f0_wave_t* midi_data = (cmd_f0_wave_t*)effect->data;
		midi_data->common.direction = 0x40;
		
		// TODO: convert from 16/8-bit presentation

		midi_data->precise_dir = 0x7f;
		midi_data->e_y1 = 0x7f;
		midi_data->e_x1 = 0x0000;
		midi_data->p_amplitude = 0x07f;
		midi_data->e_y2 = 0x7f;
		midi_data->p_y_offset = 0x3e;
		midi_data->e_y2 = 0x7f;
		midi_data->p_y_offset = 0x3e;
		
		if (data->effectType == USB_EFFECT_RAMP) {
			midi_data->p_x_offset = 0x0000;
			midi_data->e_x2 = 0x1e6e;
			midi_data->p_t = 0x1e6e;
		} else {
			midi_data->p_x_offset = 0x4000; // 0x00 0x40
			midi_data->e_x2 = 0x1265;
			midi_data->p_t = 0x0374;
		}
	}
	break;
	
	case USB_EFFECT_CONSTANT:
	{
	}
	break;

	case USB_EFFECT_SPRING:
	case USB_EFFECT_DAMPER:
	case USB_EFFECT_INERTIA:
	
	case USB_EFFECT_FRICTION:
	{
		cmd_f0_friction_t* midi_data = (cmd_f0_friction_t*)effect->data;
		midi_data->positive_coefficient = 0x7e;
	}
	break;
	
	case USB_EFFECT_CUSTOM:
	default:
	{
	}
	break;
	}
}
