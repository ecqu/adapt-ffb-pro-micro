/*
 * Host-side regression test for the SideWinder Wheel phase and F3 command
 * mappings. This includes the production source directly so its static phase
 * conversion helpers are tested without modifying their linkage for tests.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../ffb-wheel.c"

static uint8_t last_tx[16];
static uint16_t last_tx_len;
static unsigned tx_count;
static uint8_t sent_address_log[32];
static uint16_t sent_value_log[32];
static unsigned sent_log_count;

void WaitMs(int ms) { (void)ms; }

void FfbSendData(const uint8_t *data, uint16_t len)
{
	assert(len <= sizeof(last_tx));
	memcpy(last_tx, data, len);
	last_tx_len = len;
	if (len == 6 && data[0] == 0xf1 && sent_log_count < 32) {
		sent_address_log[sent_log_count] = (uint8_t)(data[2] & 0x3f);
		sent_value_log[sent_log_count] = (uint16_t)data[4] | ((uint16_t)data[5] << 7);
		sent_log_count++;
	}
	tx_count++;
}

uint8_t FfbSetParamMidi_14bit(uint8_t state, volatile uint16_t *param,
	uint8_t effectId, uint8_t address, uint16_t value)
{
	(void)state; (void)effectId; (void)address;
	if (*param == value) return 0;
	*param = value;
	return 1;
}

uint8_t FfbSetParamMidi_7bit(uint8_t state, volatile uint8_t *param,
	uint8_t effectId, uint8_t address, uint8_t value)
{
	(void)state; (void)effectId; (void)address;
	if (*param == value) return 0;
	*param = value;
	return 1;
}

static void test_phase_conversion(void)
{
	static const uint8_t phase[] = {0, 64, 128, 192, 255};
	static const uint16_t midi14[] = {0x2000, 0x3000, 0x0000, 0x1000, 0x1fc0};
	static const uint16_t f0packed[] = {0x4000, 0x6000, 0x0000, 0x2000, 0x3f40};
	unsigned i;

	for (i = 0; i < sizeof(phase); ++i) {
		assert(FfbwheelPhaseToMidi14(phase[i]) == midi14[i]);
		assert(FfbwheelPhaseToF0Bytes(midi14[i]) == f0packed[i]);
	}
}

static void test_phase_update_after_upload(void)
{
	TEffectState effect;
	USB_FFBReport_SetPeriodic_Output_Data_t report;
	volatile cmd_f0_wave_t *wave;

	memset(&effect, 0, sizeof(effect));
	memset(&report, 0, sizeof(report));
	effect.state = MEffectState_SentToJoystick;
	effect.share_data[0] = 0xff; /* Set Effect gain 100%. */
	effect.share_data[2] = 0xf4; /* cached period 500ms */
	effect.share_data[3] = 0x01;
	effect.share_data[5] = 0;    /* previous USB phase */
	effect.share_data[6] = 1;    /* phase cache valid */
	wave = (volatile cmd_f0_wave_t *)effect.data;
	wave->p_amplitude = 0;
	wave->p_y_offset = 62; /* signed USB offset 0 maps to wheel value 62 */
	wave->p_x_offset = 0x4000;

	report.effectBlockIndex = 2;
	report.magnitude = 0;
	report.offset = 0;
	report.phase = 128;
	report.period = 500;
	tx_count = 0;

	FfbwheelSetPeriodic(&report, &effect);
	assert(tx_count == 1);
	assert(last_tx_len == 6);
	/* phase=128 maps to signed-14 zero; attr 0x04, effect id 2. */
	assert(memcmp(last_tx, (const uint8_t[]){0xf1, 0x09, 0x04, 0x02, 0x00, 0x00}, 6) == 0);
}

static void test_phase_before_upload(void)
{
	TEffectState effect;
	USB_FFBReport_SetPeriodic_Output_Data_t report;
	volatile cmd_f0_wave_t *wave;

	memset(&effect, 0, sizeof(effect));
	memset(&report, 0, sizeof(report));
	effect.share_data[0] = 0xff;
	effect.share_data[2] = 0xf4;
	effect.share_data[3] = 0x01;
	effect.share_data[5] = 0;
	effect.share_data[6] = 1;
	wave = (volatile cmd_f0_wave_t *)effect.data;
	wave->p_y_offset = 62;

	report.effectBlockIndex = 2;
	report.offset = 0;
	report.phase = 64;
	report.period = 500;
	tx_count = 0;

	FfbwheelSetPeriodic(&report, &effect);
	assert(tx_count == 0); /* F0 template is updated, no F1 yet. */
	assert(wave->p_x_offset == 0x6000);
}

static void test_f3_device_controls(void)
{
	static const uint8_t controls[] = {
		USB_DCTRL_ACTUATORS_ENABLE,
		USB_DCTRL_ACTUATORS_DISABLE,
		USB_DCTRL_STOPALL,
		USB_DCTRL_RESET,
		USB_DCTRL_PAUSE,
		USB_DCTRL_CONTINUE
	};
	static const uint8_t expected[] = {0x2e, 0x3f, 0x6a, 0x1d, 0x48, 0x59};
	unsigned i;

	for (i = 0; i < sizeof(controls); ++i) {
		tx_count = 0;
		assert(FfbwheelDeviceControl(controls[i]) == 1);
		assert(tx_count == 1 && last_tx_len == 2);
		assert(last_tx[0] == 0xf3 && last_tx[1] == expected[i]);
	}
	assert(FfbwheelDeviceControl(0) == 0);
}

static void clear_tx_log(void)
{
	tx_count = 0;
	sent_log_count = 0;
}

static void test_envelope_no_attack_is_immediate(void)
{
	TEffectState effect;
	USB_FFBReport_CreateNewEffect_Feature_Data_t create;
	USB_FFBReport_SetEffect_Output_Data_t setEffect;
	USB_FFBReport_SetEnvelope_Output_Data_t envelope;
	volatile cmd_f0_wave_t* wave;

	memset(&effect, 0, sizeof(effect));
	memset(&create, 0, sizeof(create));
	memset(&setEffect, 0, sizeof(setEffect));
	memset(&envelope, 0, sizeof(envelope));

	/* FfbOnCreateNewEffect sets the wheel MIDI waveform before this callback. */
	((midi_data_common_t*)effect.data)->waveForm = 0x02; /* sine */
	create.effectType = USB_EFFECT_SINE;
	FfbwheelCreateNewEffect(&create, &effect);

	setEffect.effectBlockIndex = 2;
	setEffect.effectType = USB_EFFECT_SINE;
	setEffect.duration = 60000;
	setEffect.gain = 128;
	FfbwheelSetEffect(&setEffect, &effect);

	wave = (volatile cmd_f0_wave_t*)effect.data;
	envelope.effectBlockIndex = 2;
	/* All-zero report is what the Linux tester sends when envelope is off. */
	clear_tx_log();
	FfbwheelSetEnvelope(&envelope, &effect);

	assert(tx_count == 0); /* F0 is not uploaded yet, so no F1 commands. */
	assert(wave->e_y1 == 0x7f);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(0));
	assert(wave->e_y2 == 0x7f);
	assert(wave->e_x2 == FfbwheelPackF0Midi14(1000));

	/* The USB infinite-time sentinel must not create an immediate fade. */
	envelope.fadeTime = USB_DURATION_INFINITE;
	clear_tx_log();
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(wave->e_y1 == 0x7f && wave->e_y2 == 0x7f);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(0));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(1000));
}

static void test_envelope_attack_fade_and_gain_scaling(void)
{
	TEffectState effect;
	USB_FFBReport_CreateNewEffect_Feature_Data_t create;
	USB_FFBReport_SetEffect_Output_Data_t setEffect;
	USB_FFBReport_SetEnvelope_Output_Data_t envelope;
	volatile cmd_f0_wave_t* wave;
	memset(&effect, 0, sizeof(effect));
	memset(&create, 0, sizeof(create));
	memset(&setEffect, 0, sizeof(setEffect));
	memset(&envelope, 0, sizeof(envelope));

	((midi_data_common_t*)effect.data)->waveForm = 0x02; /* sine */
	create.effectType = USB_EFFECT_SINE;
	FfbwheelCreateNewEffect(&create, &effect);

	setEffect.effectBlockIndex = 2;
	setEffect.effectType = USB_EFFECT_SINE;
	setEffect.duration = 60000;
	setEffect.gain = 128; /* 50% effect gain */
	FfbwheelSetEffect(&setEffect, &effect);

	wave = (volatile cmd_f0_wave_t*)effect.data;
	envelope.effectBlockIndex = 2;
	envelope.attackLevel = 0;
	envelope.fadeLevel = 255;
	envelope.attackTime = 10000;
	envelope.fadeTime = 10000;
	FfbwheelSetEnvelope(&envelope, &effect);

	/* Timeline positions: 10s/60s and (60s-10s)/60s. */
	assert(wave->e_x1 == FfbwheelPackF0Midi14(167));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(833));
	assert(wave->e_y1 == 0);
	assert(wave->e_y2 == 64); /* full fade level scaled by 50% gain */

	/* Now simulate a loaded effect and change the envelope parameters. */
	effect.state |= MEffectState_SentToJoystick;
	envelope.attackLevel = 255;
	envelope.fadeLevel = 255;
	envelope.attackTime = 15000;
	envelope.fadeTime = 20000;
	clear_tx_log();
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(tx_count == 3); /* x1, x2 and attack level changed; fade level did not. */
	assert(sent_address_log[0] == 0x06 && sent_value_log[0] == 250);
	assert(sent_address_log[1] == 0x08 && sent_value_log[1] == 667);
	assert(sent_address_log[2] == 0x05 && sent_value_log[2] == 64);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(250));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(667));
	assert(wave->e_y1 == 64);
	assert(wave->e_y2 == 64);

	/* SetEffect gain updates must also rescale the envelope endpoints. */
	setEffect.gain = 64; /* 25% */
	clear_tx_log();
	FfbwheelSetEffect(&setEffect, &effect);
	assert(tx_count == 2);
	assert(sent_address_log[0] == 0x05 && sent_value_log[0] == 32);
	assert(sent_address_log[1] == 0x09 && sent_value_log[1] == 32);
	assert(wave->e_y1 == 32);
	assert(wave->e_y2 == 32);
	assert((last_tx[2] & 0x3f) == 0x09);
	assert(last_tx[4] == 32 && last_tx[5] == 0);

	/* Turning the envelope off restores neutral full-level endpoints. */
	memset(&envelope, 0, sizeof(envelope));
	envelope.effectBlockIndex = 2;
	clear_tx_log();
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(wave->e_y1 == 0x7f && wave->e_y2 == 0x7f);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(0));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(1000));
}

static void test_envelope_recalculates_when_duration_changes(void)
{
	TEffectState effect;
	USB_FFBReport_CreateNewEffect_Feature_Data_t create;
	USB_FFBReport_SetEffect_Output_Data_t setEffect;
	USB_FFBReport_SetEnvelope_Output_Data_t envelope;
	volatile cmd_f0_wave_t* wave;

	memset(&effect, 0, sizeof(effect));
	memset(&create, 0, sizeof(create));
	memset(&setEffect, 0, sizeof(setEffect));
	memset(&envelope, 0, sizeof(envelope));
	((midi_data_common_t*)effect.data)->waveForm = 0x02;
	create.effectType = USB_EFFECT_SINE;
	FfbwheelCreateNewEffect(&create, &effect);

	setEffect.effectBlockIndex = 2;
	setEffect.effectType = USB_EFFECT_SINE;
	setEffect.duration = 60000;
	setEffect.gain = 255;
	FfbwheelSetEffect(&setEffect, &effect);
	wave = (volatile cmd_f0_wave_t*)effect.data;

	envelope.effectBlockIndex = 2;
	envelope.attackLevel = 255;
	envelope.fadeLevel = 255;
	envelope.attackTime = 10000;
	envelope.fadeTime = 10000;
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(167));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(833));

	/* Changing duration must recompute normalized envelope coordinates. */
	effect.state |= MEffectState_SentToJoystick;
	setEffect.duration = 30000;
	clear_tx_log();
	FfbwheelSetEffect(&setEffect, &effect);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(333));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(667));
	assert(tx_count == 2);
	assert(sent_address_log[0] == 0x06 && sent_value_log[0] == 333);
	assert(sent_address_log[1] == 0x08 && sent_value_log[1] == 667);
}

static void test_envelope_position_update_order(void)
{
	TEffectState effect;
	USB_FFBReport_SetEnvelope_Output_Data_t envelope;
	volatile cmd_f0_wave_t* wave;

	memset(&effect, 0, sizeof(effect));
	memset(&envelope, 0, sizeof(envelope));
	((midi_data_common_t*)effect.data)->waveForm = 0x02;
	wave = (volatile cmd_f0_wave_t*)effect.data;
	effect.state = MEffectState_SentToJoystick;
	effect.share_data[0] = 0xff;
	effect.share_data[WHEEL_ENV_SHARE_DUR_L] = 0xe8; /* 1000 ms */
	effect.share_data[WHEEL_ENV_SHARE_DUR_H] = 0x03;
	wave->e_x1 = FfbwheelPackF0Midi14(100);
	wave->e_x2 = FfbwheelPackF0Midi14(200);
	wave->e_y1 = 0x7f;
	wave->e_y2 = 0x7f;
	envelope.effectBlockIndex = 2;
	envelope.attackLevel = 255;
	envelope.fadeLevel = 255;

	/* Moving x1 right past the old x2 must move x2 first. */
	envelope.attackTime = 300;
	envelope.fadeTime = 100;
	clear_tx_log();
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(sent_log_count == 2);
	assert(sent_address_log[0] == 0x08);
	assert(sent_address_log[1] == 0x06);
	assert(FfbwheelUnpackF0Midi14(wave->e_x1) == 300);
	assert(FfbwheelUnpackF0Midi14(wave->e_x2) == 900);

	/* Moving x2 left past the old x1 must move x1 first. */
	envelope.attackTime = 100;
	envelope.fadeTime = 800;
	clear_tx_log();
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(sent_log_count == 2);
	assert(sent_address_log[0] == 0x06);
	assert(sent_address_log[1] == 0x08);
	assert(FfbwheelUnpackF0Midi14(wave->e_x1) == 100);
	assert(FfbwheelUnpackF0Midi14(wave->e_x2) == 200);
}

static void test_envelope_overlap_and_infinite_duration(void)
{
	TEffectState effect;
	USB_FFBReport_CreateNewEffect_Feature_Data_t create;
	USB_FFBReport_SetEffect_Output_Data_t setEffect;
	USB_FFBReport_SetEnvelope_Output_Data_t envelope;
	volatile cmd_f0_wave_t* wave;

	memset(&effect, 0, sizeof(effect));
	memset(&create, 0, sizeof(create));
	memset(&setEffect, 0, sizeof(setEffect));
	memset(&envelope, 0, sizeof(envelope));

	((midi_data_common_t*)effect.data)->waveForm = 0x02;
	create.effectType = USB_EFFECT_SINE;
	FfbwheelCreateNewEffect(&create, &effect);
	setEffect.effectBlockIndex = 2;
	setEffect.effectType = USB_EFFECT_SINE;
	setEffect.duration = 60000;
	setEffect.gain = 255;
	FfbwheelSetEffect(&setEffect, &effect);
	wave = (volatile cmd_f0_wave_t*)effect.data;

	/* Requested attack and fade overlap; enforce the wheel's x1 < x2 rule. */
	envelope.effectBlockIndex = 2;
	envelope.attackLevel = 255;
	envelope.fadeLevel = 255;
	envelope.attackTime = 40000;
	envelope.fadeTime = 30000;
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(499));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(500));

	/* Infinite effects cannot fade at an end that never arrives. */
	setEffect.duration = USB_DURATION_INFINITE;
	FfbwheelSetEffect(&setEffect, &effect);
	envelope.attackTime = 500;
	envelope.fadeTime = 1000;
	FfbwheelSetEnvelope(&envelope, &effect);
	assert(wave->e_x1 == FfbwheelPackF0Midi14(500));
	assert(wave->e_x2 == FfbwheelPackF0Midi14(1000));
	assert(wave->e_y2 == 0x7f);
}

int main(void)
{
	test_phase_conversion();
	test_phase_update_after_upload();
	test_phase_before_upload();
	test_f3_device_controls();
	test_envelope_no_attack_is_immediate();
	test_envelope_attack_fade_and_gain_scaling();
	test_envelope_recalculates_when_duration_changes();
	test_envelope_position_update_order();
	test_envelope_overlap_and_infinite_duration();
	puts("Wheel phase, device-control and envelope tests passed.");
	return 0;
}
