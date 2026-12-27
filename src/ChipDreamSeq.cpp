#include "plugin.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <random>
#include <string>
#include <vector>

// Standard module-menu shortcut fallback for keyboard/RackAccess users.
// RackAccess normally handles Command+Enter (Control+Enter on macOS); if its
// key hook is inactive or throws while building a menu, Rack's own key
// dispatch reaches the module widget and opens the same context menu.
static bool warriorIsModuleMenuKey(int key, int mods, int action) {
	if (action != GLFW_PRESS || (key != GLFW_KEY_ENTER && key != GLFW_KEY_KP_ENTER))
		return false;
	int m = mods & RACK_MOD_MASK;
	if (m == RACK_MOD_CTRL)
		return true;
#if defined ARCH_MAC
	if (m == GLFW_MOD_CONTROL)
		return true;
#endif
	return false;
}


// Chip Dream Seq (Warrior Audio Labs): accessible LSDJ-style
// tracker sequencer (sequencer capability only). Song (255
// rows x 4 tracks) -> shared Chains (128) -> shared Phrases
// (255 x 16 steps), Tables (32), Grooves (16), full command
// set, live cueing, focused-cell editor. Clean-room from the
// public LSDJ manuals' documented behaviour + Pan Docs ranges.

static float cdsSan(float v) { return std::isfinite(v) ? v : 0.f; }
static float cdsClamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
static int cdsClampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float cdsClampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static bool cdsParseFloat(const std::string& s, float* out) {
	const char* c = s.c_str();
	while (*c && !((*c >= '0' && *c <= '9') || *c == '-' || *c == '+')) c++;
	if (!*c) return false;
	char* end = nullptr;
	float v = std::strtof(c, &end);
	if (end == c || !std::isfinite(v)) return false;
	*out = v;
	return true;
}
static std::string cdsNoteName(int midi) {
	static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	int m = cdsClampi(midi, 0, 127);
	return string::f("%s%d", names[m % 12], m / 12 - 1);
}
static const char* const CDS_CMD_NAMES[20] = {
	"Off", "Table", "Maybe", "Chord", "Delay Note", "Envelope", "Frame/Fine-Tune", "Groove",
	"Hop", "Kill", "Slide", "Master Volume", "Output (Pan)", "Pitch Bend", "Retrigger/Resync",
	"Sweep/Shape", "Tempo", "Vibrato", "Duty/Wave Frame", "Randomize"
};
static const float CDS_VIB_DEPTH[16] = {0.f, 0.125f, 0.25f, 0.375f, 0.5f, 0.75f, 1.f, 1.5f,
	2.f, 2.5f, 3.f, 3.5f, 4.f, 5.f, 6.f, 8.f};
static const int CDS_RETRIG_TICKS[16] = {1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 0};

struct CDSNumberQuantity : ParamQuantity {
	std::string getDisplayValueString() override;
};
struct CDSStepRowQuantity : ParamQuantity {
	std::string getDisplayValueString() override;
};
struct CDSPositionQuantity : ParamQuantity {
	std::string getDisplayValueString() override;
	float getDisplayValue() override { return 0.f; }
	void setDisplayValue(float v) override { (void) v; }
};
struct CDSPoolKnobQuantity : ParamQuantity {
	int slot = 1;
	std::string getLabel() override;
	std::string getDisplayValueString() override;
};
struct CDSPoolSelectQuantity : ParamQuantity {
	int slot = 1;
	std::string getLabel() override;
	std::string getDisplayValueString() override;
	void setDisplayValueString(std::string s) override;
};
struct CDSPoolSwitchQuantity : ParamQuantity {
	std::string getLabel() override;
	std::string getDisplayValueString() override;
};

enum PoolField {
	CS_NONE = -1, CS_CHAINSEL, CS_PHRASESEL, CS_CHAINLEN,
	CS_INSTRSEL, CS_CMD1, CS_CMD2, CS_VOLUME, CS_VAL1, CS_VAL2, CS_NOTE,
	CS_ENVVOL, CS_ENVDUR, CS_TRANSPOSE, CS_TICKS,
	CS_ASSIGN_TARGET, CS_ASSIGN_TABLE
};

struct ChipDreamSeq : Module {
	enum ParamId {
		RUN_SWITCH_PARAM, BPM_KNOB_PARAM, LIVE_MODE_PARAM, SCALE_SELECTOR_PARAM, ROOT_SELECTOR_PARAM,
		POSITION_STATUS_PARAM,
		PU1_MUTE_PARAM, PU1_SOLO_PARAM, PU1_CUE_PARAM, PU1_GROOVE_PARAM,
		PU2_MUTE_PARAM, PU2_SOLO_PARAM, PU2_CUE_PARAM, PU2_GROOVE_PARAM,
		WAV_MUTE_PARAM, WAV_SOLO_PARAM, WAV_CUE_PARAM, WAV_GROOVE_PARAM,
		NOI_MUTE_PARAM, NOI_SOLO_PARAM, NOI_CUE_PARAM, NOI_GROOVE_PARAM,
		SCREEN_SELECTOR_PARAM, TRACK_SELECTOR_PARAM, NUMBER_SELECTOR_PARAM, STEP_ROW_SELECTOR_PARAM,
		EDITOR_SELECT_1_PARAM, EDITOR_SELECT_2_PARAM, EDITOR_SELECT_3_PARAM, EDITOR_SELECT_4_PARAM,
		EDITOR_SWITCH_1_PARAM,
		EDITOR_KNOB_1_PARAM, EDITOR_KNOB_2_PARAM, EDITOR_KNOB_3_PARAM, EDITOR_KNOB_4_PARAM,
		EDITOR_KNOB_5_PARAM, EDITOR_KNOB_6_PARAM, EDITOR_KNOB_7_PARAM,
		PARAMS_LEN
	};
	enum InputId { CLOCK_INPUT, INPUTS_LEN };
	enum OutputId {
		PU1_PITCH_OUTPUT, PU1_GATE_OUTPUT, PU1_INSTRUMENT_OUTPUT, PU1_INSTRUMENT_TRIGGER_OUTPUT, PU1_VOLUME_OUTPUT, PU1_PAN_OUTPUT,
		PU2_PITCH_OUTPUT, PU2_GATE_OUTPUT, PU2_INSTRUMENT_OUTPUT, PU2_INSTRUMENT_TRIGGER_OUTPUT, PU2_VOLUME_OUTPUT, PU2_PAN_OUTPUT,
		WAV_PITCH_OUTPUT, WAV_GATE_OUTPUT, WAV_INSTRUMENT_OUTPUT, WAV_INSTRUMENT_TRIGGER_OUTPUT, WAV_VOLUME_OUTPUT, WAV_PAN_OUTPUT,
		NOI_PITCH_OUTPUT, NOI_GATE_OUTPUT, NOI_INSTRUMENT_OUTPUT, NOI_INSTRUMENT_TRIGGER_OUTPUT, NOI_VOLUME_OUTPUT, NOI_PAN_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId { LIGHTS_LEN };

	struct PatStep {
		int16_t note = -1; // -1 off(hold), -2 cut, else MIDI 0..127
		int8_t volume = -1; // -1 none, else 0..100
		int8_t instrument = -1; // -1 none, else 0..31
		uint8_t cmd1 = 0, val1 = 0, cmd2 = 0, val2 = 0;
	};
	struct TableRow {
		int8_t envByte = -1; // -1 none, else (amp<<4)|dur (dur 15 = H loop marker)
		int8_t transpose = -128; // -128 none, else -12..12
		uint8_t cmd1 = 0, val1 = 0, cmd2 = 0, val2 = 0;
	};
	struct ChainData {
		int length = 1;
		int16_t phrases[64] = {};
		int8_t transpose[64] = {};
	};
	int16_t song[255][4];
	ChainData chains[128];
	PatStep phrases[255][16];
	TableRow tables[32][16];
	int grooves[16][16];
	int tableAssign[3][32]; // -1 none, else table 0..31

	int curScreen = 2; // 0 Song 1 Chain 2 Phrase 3 Table 4 Groove
	int curTrack = 0;
	int curNumber = 0;
	int curStepRow = 0;
	int lastScreen = -1, lastTrack = -1, lastNumber = -1, lastStepRow = -1;
	int poolIds[12];
	float lastPool[12] = {};
	std::recursive_mutex dataMutex;
	std::string positionText = "Stopped";
	std::mt19937 rng{1234567u};

	struct TrackPlay {
		int songRow = 0;
		int chainIdx = -1;
		int chainPos = 0;
		int phraseIdx = -1;
		int stepPos = 0;
		int tickInStep = 0;
		float tickAcc = 0.f;
		int gateSamples = 0;
		float pitchV = 0.f;
		float vol = 0.8f;
		float pan = 0.f;
		bool panNone = false;
		int curInstrument = -1;
		int trigSamples = 0;
		int queuedChain = -1;
		bool cuePhraseBoundary = false;
		int groove = 0;
		bool playing = false;
		float bendSemi = 0.f;
		float bendRate = 0.f; // semitones per step (Pitch Bend command)
		float vibPhase = 0.f;
		float vibDepth = 0.f;
		int vibSpeed = 0;
		float slideFrom = 0.f, slideTo = 0.f;
		int slideTicksLeft = 0, slideTicksTotal = 0;
		int chordX = 0, chordY = 0, chordTick = 0;
		int delayTicks = 0;
		int pendingNote = -1000;
		int killTicksLeft = -1;
		int retrigTicks = 0;
		float retrigVolDelta = 0.f;
		int retrigCount = 0;
		float envVolOverride = -1.f;
		int envDir = 0, envSpeed = 0, envTimer = 0;
		float frameFineSemi = 0.f;
		int activeTable = -1;
		int tableRow = 0;
		int tableTickInRow = 0;
		int tableTranspose = 0;
		int lastCmd = 0, lastVal = 0;
		float sweepSemiPerTick = 0.f;
		bool phraseDirect = false;
		int restSteps = 0;
		int hopKind = 0; // 0 none 1 next-phrase 2 hop-back 3 stop
		int hopStep = 0;
		int hopCount = 0;
		bool stepMuted = false;
		bool retrigActive = false;
		bool prevCue = false;
		int envOverrideVol = -1;
		float baseMidi = 60.f;
		int noteVolSamples = 0;
	};
	TrackPlay tp[4];
	int currentBpm = 140;
	float masterVolL = 1.f, masterVolR = 1.f;
	bool wasRunning = false;
	dsp::SchmittTrigger clockTrig;
	double clockInterval = 0.125 * 44100.0;
	double sinceClock = 0.0;
	bool clockSeeded = false;
	// Clipboard / editing state
	PatStep clipStep;
	PatStep clipPhrase[16];
	bool hasClipStep = false, hasClipPhrase = false;
	int markStartStep = -1, markEndStep = -1;

	float paramVal(int id) { return cdsSan(params[id].getValue()); }
	int paramInt(int id) { return (int) std::round(paramVal(id)); }
	int quantizeNote(int midi) {
		int scale = cdsClampi(paramInt(SCALE_SELECTOR_PARAM), 0, 7);
		if (scale == 0) return cdsClampi(midi, 0, 127);
		static const int iv[8][7] = {
			{0, 1, 2, 3, 4, 5, 6}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10},
			{0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 7, 9, 0, 0}, {0, 3, 5, 7, 10, 0, 0}, {0, 3, 5, 6, 7, 10, 0}};
		static const int counts[8] = {12, 7, 7, 7, 7, 5, 5, 6};
		int root = cdsClampi(paramInt(ROOT_SELECTOR_PARAM), 0, 11);
		int rel = ((midi - root) % 12 + 12) % 12;
		int best = 0, bestErr = 100;
		for (int cand = -12; cand <= 24; cand++) {
			int relC = ((cand % 12) + 12) % 12;
			bool inScale = false;
			if (scale == 1) { /* handled by iv table below */ }
			for (int k = 0; k < counts[scale]; k++) if (iv[scale][k] == relC) { inScale = true; break; }
			if (!inScale && !(scale == 0)) continue;
			int err = std::abs(cand - rel);
			if (err < bestErr) { bestErr = err; best = cand; }
		}
		return cdsClampi(midi - rel + best, 0, 127);
	}
	static int poolParamId(int kind, int slot) {
		if (kind == 1) return EDITOR_SELECT_1_PARAM + slot - 1;
		if (kind == 2) return EDITOR_SWITCH_1_PARAM;
		return EDITOR_KNOB_1_PARAM + slot - 1;
	}
	int poolField(int screen, int kind, int slot) {
		if (screen == 0) { // Song
			if (kind == 1 && slot == 1) return CS_CHAINSEL;
			return CS_NONE;
		}
		if (screen == 1) { // Chain
			if (kind == 1 && slot == 1) return CS_PHRASESEL;
			if (kind == 1 && slot == 2) return CS_CHAINLEN;
			if (kind == 0 && slot == 1) return CS_TRANSPOSE;
			return CS_NONE;
		}
		if (screen == 2) { // Phrase
			if (kind == 1 && slot == 1) return CS_INSTRSEL;
			if (kind == 1 && slot == 2) return CS_CMD1;
			if (kind == 1 && slot == 3) return CS_CMD2;
			if (kind == 0 && slot == 1) return CS_VOLUME;
			if (kind == 0 && slot == 2) return CS_VAL1;
			if (kind == 0 && slot == 3) return CS_VAL2;
			if (kind == 0 && slot == 4) return CS_NOTE;
			return CS_NONE;
		}
		if (screen == 3) { // Table
			if (kind == 1 && slot == 1) return CS_ASSIGN_TARGET;
			if (kind == 1 && slot == 2) return CS_ASSIGN_TABLE;
			if (kind == 1 && slot == 3) return CS_CMD1;
			if (kind == 0 && slot == 1) return CS_ENVVOL;
			if (kind == 0 && slot == 2) return CS_ENVDUR;
			if (kind == 0 && slot == 3) return CS_TRANSPOSE;
			if (kind == 0 && slot == 4) return CS_VAL1;
			if (kind == 0 && slot == 5) return CS_CMD2;
			if (kind == 0 && slot == 6) return CS_VAL2;
			return CS_NONE;
		}
		// Groove
		if (kind == 0 && slot == 1) return CS_TICKS;
		return CS_NONE;
	}

	ChipDreamSeq() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int r = 0; r < 255; r++) for (int t = 0; t < 4; t++) song[r][t] = -1;
		for (int c = 0; c < 128; c++) {
			chains[c].length = 1;
			for (int i = 0; i < 64; i++) { chains[c].phrases[i] = -1; chains[c].transpose[i] = 0; }
		}
		for (int g = 0; g < 16; g++) for (int s = 0; s < 16; s++) grooves[g][s] = 6;
		for (int t = 0; t < 3; t++) for (int i = 0; i < 32; i++) tableAssign[t][i] = -1;
		for (int t = 0; t < 4; t++) tp[t].groove = 0;

		configSwitch(RUN_SWITCH_PARAM, 0.f, 1.f, 0.f, "Run", {"Off", "On"});
		configParam(BPM_KNOB_PARAM, 40.f, 295.f, 140.f, "BPM", " BPM");
		configSwitch(LIVE_MODE_PARAM, 0.f, 1.f, 0.f, "Live Mode", {"Off", "On"});
		configSwitch(SCALE_SELECTOR_PARAM, 0.f, 7.f, 0.f, "Scale",
			{"Chromatic", "Major", "Minor (Natural)", "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Blues"});
		configSwitch(ROOT_SELECTOR_PARAM, 0.f, 11.f, 0.f, "Root", {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"});
		configParam<CDSPositionQuantity>(POSITION_STATUS_PARAM, 0.f, 1.f, 0.f, "Playback Position");
		const char* trackNames[4] = {"Pulse 1", "Pulse 2", "Wave", "Noise"};
		configSwitch(PU1_MUTE_PARAM, 0.f, 1.f, 0.f, "Pulse 1 Mute", {"Off", "On"});
		configSwitch(PU1_SOLO_PARAM, 0.f, 1.f, 0.f, "Pulse 1 Solo", {"Off", "On"});
		configButton(PU1_CUE_PARAM, "Pulse 1 Cue");
		configSwitch(PU1_GROOVE_PARAM, 0.f, 15.f, 0.f, "Pulse 1 Groove", {"Groove 0", "Groove 1", "Groove 2", "Groove 3", "Groove 4", "Groove 5", "Groove 6", "Groove 7", "Groove 8", "Groove 9", "Groove 10", "Groove 11", "Groove 12", "Groove 13", "Groove 14", "Groove 15"});
		configSwitch(PU2_MUTE_PARAM, 0.f, 1.f, 0.f, "Pulse 2 Mute", {"Off", "On"});
		configSwitch(PU2_SOLO_PARAM, 0.f, 1.f, 0.f, "Pulse 2 Solo", {"Off", "On"});
		configButton(PU2_CUE_PARAM, "Pulse 2 Cue");
		configSwitch(PU2_GROOVE_PARAM, 0.f, 15.f, 0.f, "Pulse 2 Groove", {"Groove 0", "Groove 1", "Groove 2", "Groove 3", "Groove 4", "Groove 5", "Groove 6", "Groove 7", "Groove 8", "Groove 9", "Groove 10", "Groove 11", "Groove 12", "Groove 13", "Groove 14", "Groove 15"});
		configSwitch(WAV_MUTE_PARAM, 0.f, 1.f, 0.f, "Wave Mute", {"Off", "On"});
		configSwitch(WAV_SOLO_PARAM, 0.f, 1.f, 0.f, "Wave Solo", {"Off", "On"});
		configButton(WAV_CUE_PARAM, "Wave Cue");
		configSwitch(WAV_GROOVE_PARAM, 0.f, 15.f, 0.f, "Wave Groove", {"Groove 0", "Groove 1", "Groove 2", "Groove 3", "Groove 4", "Groove 5", "Groove 6", "Groove 7", "Groove 8", "Groove 9", "Groove 10", "Groove 11", "Groove 12", "Groove 13", "Groove 14", "Groove 15"});
		configSwitch(NOI_MUTE_PARAM, 0.f, 1.f, 0.f, "Noise Mute", {"Off", "On"});
		configSwitch(NOI_SOLO_PARAM, 0.f, 1.f, 0.f, "Noise Solo", {"Off", "On"});
		configButton(NOI_CUE_PARAM, "Noise Cue");
		configSwitch(NOI_GROOVE_PARAM, 0.f, 15.f, 0.f, "Noise Groove", {"Groove 0", "Groove 1", "Groove 2", "Groove 3", "Groove 4", "Groove 5", "Groove 6", "Groove 7", "Groove 8", "Groove 9", "Groove 10", "Groove 11", "Groove 12", "Groove 13", "Groove 14", "Groove 15"});
		configSwitch(SCREEN_SELECTOR_PARAM, 0.f, 4.f, 2.f, "Screen", {"Song", "Chain", "Phrase", "Table", "Groove"});
		configSwitch(TRACK_SELECTOR_PARAM, 0.f, 3.f, 0.f, "Track", {"Pulse 1", "Pulse 2", "Wave", "Noise"});
		configParam<CDSNumberQuantity>(NUMBER_SELECTOR_PARAM, 0.f, 254.f, 0.f, "Number");
		getParamQuantity(NUMBER_SELECTOR_PARAM)->snapEnabled = true;
		configParam<CDSStepRowQuantity>(STEP_ROW_SELECTOR_PARAM, 0.f, 254.f, 0.f, "Step / Row");
		getParamQuantity(STEP_ROW_SELECTOR_PARAM)->snapEnabled = true;
		configParam<CDSPoolSelectQuantity>(EDITOR_SELECT_1_PARAM, 0.f, 128.f, 0.f, "Editor Selector 1");
		configParam<CDSPoolSelectQuantity>(EDITOR_SELECT_2_PARAM, 0.f, 255.f, 0.f, "Editor Selector 2");
		configParam<CDSPoolSelectQuantity>(EDITOR_SELECT_3_PARAM, 0.f, 255.f, 0.f, "Editor Selector 3");
		configParam<CDSPoolSelectQuantity>(EDITOR_SELECT_4_PARAM, 0.f, 255.f, 0.f, "Editor Selector 4");
		for (int s = 1; s <= 4; s++) {
			getParamQuantity(EDITOR_SELECT_1_PARAM + s - 1)->snapEnabled = true;
			if (auto* q = dynamic_cast<CDSPoolSelectQuantity*>(getParamQuantity(EDITOR_SELECT_1_PARAM + s - 1))) q->slot = s;
		}
		configParam<CDSPoolSwitchQuantity>(EDITOR_SWITCH_1_PARAM, 0.f, 1.f, 0.f, "Editor Switch");
		getParamQuantity(EDITOR_SWITCH_1_PARAM)->snapEnabled = true;
		for (int k = 1; k <= 7; k++) {
			configParam<CDSPoolKnobQuantity>(EDITOR_KNOB_1_PARAM + k - 1, -12.f, 255.f, 0.f, "Editor Control");
			if (auto* q = dynamic_cast<CDSPoolKnobQuantity*>(getParamQuantity(EDITOR_KNOB_1_PARAM + k - 1))) q->slot = k;
		}
		poolIds[0] = EDITOR_SELECT_1_PARAM; poolIds[1] = EDITOR_SELECT_2_PARAM;
		poolIds[2] = EDITOR_SELECT_3_PARAM; poolIds[3] = EDITOR_SELECT_4_PARAM;
		poolIds[4] = EDITOR_SWITCH_1_PARAM;
		for (int k = 0; k < 7; k++) poolIds[5 + k] = EDITOR_KNOB_1_PARAM + k;

		configInput(CLOCK_INPUT, "Clock Input");
		for (int t = 0; t < 4; t++) {
			int base = t * 6;
			std::string pre = trackNames[t];
			configOutput(base + 0, (pre + " Pitch Output").c_str());
			configOutput(base + 1, (pre + " Gate Output").c_str());
			configOutput(base + 2, (pre + " Instrument Output").c_str());
			configOutput(base + 3, (pre + " Instrument Trigger Output").c_str());
			configOutput(base + 4, (pre + " Volume Output").c_str());
			configOutput(base + 5, (pre + " Pan Output").c_str());
		}
		loadPool();
		snapshotPool();
	}

	void snapshotPool() {
		for (int i = 0; i < 12; i++) lastPool[i] = params[poolIds[i]].getValue();
	}

	void loadPool() {
		if (curScreen == 0) { // Song
			int v = song[curNumber][curTrack];
			params[poolParamId(1, 1)].setValue((float) (v + 1));
			return;
		}
		if (curScreen == 1) { // Chain
			int row = cdsClampi(curStepRow, 0, 63);
			int ph = chains[curNumber].phrases[row];
			params[poolParamId(1, 1)].setValue((float) (ph + 1));
			params[poolParamId(1, 2)].setValue((float) chains[curNumber].length);
			params[poolParamId(0, 1)].setValue((float) chains[curNumber].transpose[row]);
			return;
		}
		if (curScreen == 2) { // Phrase
			auto& st = phrases[curNumber][cdsClampi(curStepRow, 0, 15)];
			params[poolParamId(1, 1)].setValue((float) (st.instrument + 1));
			params[poolParamId(1, 2)].setValue((float) st.cmd1);
			params[poolParamId(1, 3)].setValue((float) st.cmd2);
			params[poolParamId(0, 1)].setValue((float) st.volume);
			params[poolParamId(0, 2)].setValue((float) st.val1);
			params[poolParamId(0, 3)].setValue((float) st.val2);
			int noteVal = st.note == -1 ? 0 : st.note == -2 ? 1 : cdsClampi(st.note - 36 + 2, 2, 74);
			params[poolParamId(0, 4)].setValue((float) noteVal);
			return;
		}
		if (curScreen == 3) { // Table
			int tgt = cdsClampi(paramInt(EDITOR_SELECT_1_PARAM), 0, 96);
			if (tgt > 0) {
				int ty = (tgt - 1) / 32, ins = (tgt - 1) % 32;
				params[poolParamId(1, 2)].setValue((float) (tableAssign[ty][ins] + 1));
			}
			auto& tr = tables[curNumber][cdsClampi(curStepRow, 0, 15)];
			params[poolParamId(1, 3)].setValue((float) tr.cmd1);
			params[poolParamId(0, 1)].setValue(tr.envByte < 0 ? 0.f : (float) ((tr.envByte >> 4) & 15));
			params[poolParamId(0, 2)].setValue(tr.envByte < 0 ? 0.f : (float) (tr.envByte & 15));
			params[poolParamId(0, 3)].setValue((float) (tr.transpose == -128 ? 0 : tr.transpose));
			params[poolParamId(0, 4)].setValue((float) tr.val1);
			params[poolParamId(0, 5)].setValue((float) tr.cmd2);
			params[poolParamId(0, 6)].setValue((float) tr.val2);
			return;
		}
		// Groove
		params[poolParamId(0, 1)].setValue((float) grooves[curNumber][cdsClampi(curStepRow, 0, 15)]);
	}

	void storePool() {
		if (curScreen == 0) {
			int v = cdsClampi(paramInt(poolParamId(1, 1)), 0, 128);
			song[curNumber][curTrack] = (int16_t) (v - 1);
			return;
		}
		if (curScreen == 1) {
			ChainData& ch = chains[curNumber];
			int row = cdsClampi(curStepRow, 0, 63);
			ch.phrases[row] = (int16_t) (cdsClampi(paramInt(poolParamId(1, 1)), 0, 255) - 1);
			ch.length = cdsClampi(paramInt(poolParamId(1, 2)), 1, 64);
			ch.transpose[row] = (int8_t) cdsClampi(paramInt(poolParamId(0, 1)), -12, 12);
			return;
		}
		if (curScreen == 2) {
			auto& st = phrases[curNumber][cdsClampi(curStepRow, 0, 15)];
			st.instrument = (int8_t) (cdsClampi(paramInt(poolParamId(1, 1)), 0, 32) - 1);
			st.cmd1 = (uint8_t) cdsClampi(paramInt(poolParamId(1, 2)), 0, 19);
			st.cmd2 = (uint8_t) cdsClampi(paramInt(poolParamId(1, 3)), 0, 19);
			st.volume = (int8_t) cdsClampi(paramInt(poolParamId(0, 1)), -1, 100);
			st.val1 = (uint8_t) cdsClampi(paramInt(poolParamId(0, 2)), 0, 255);
			st.val2 = (uint8_t) cdsClampi(paramInt(poolParamId(0, 3)), 0, 255);
			int nv = cdsClampi(paramInt(poolParamId(0, 4)), 0, 74);
			st.note = nv == 0 ? -1 : nv == 1 ? -2 : (int16_t) (nv - 2 + 36);
			return;
		}
		if (curScreen == 3) {
			int tgt = cdsClampi(paramInt(EDITOR_SELECT_1_PARAM), 0, 96);
			if (tgt > 0) {
				int ty = (tgt - 1) / 32, ins = (tgt - 1) % 32;
				tableAssign[ty][ins] = cdsClampi(paramInt(poolParamId(1, 2)), 0, 32) - 1;
			}
			auto& tr = tables[curNumber][cdsClampi(curStepRow, 0, 15)];
			int amp = cdsClampi(paramInt(poolParamId(0, 1)), 0, 15);
			int dur = cdsClampi(paramInt(poolParamId(0, 2)), 0, 15);
			tr.envByte = (int8_t) ((amp << 4) | dur);
			tr.transpose = (int8_t) cdsClampi(paramInt(poolParamId(0, 3)), -12, 12);
			tr.cmd1 = (uint8_t) cdsClampi(paramInt(poolParamId(1, 3)), 0, 19);
			tr.val1 = (uint8_t) cdsClampi(paramInt(poolParamId(0, 4)), 0, 255);
			tr.cmd2 = (uint8_t) cdsClampi(paramInt(poolParamId(0, 5)), 0, 19);
			tr.val2 = (uint8_t) cdsClampi(paramInt(poolParamId(0, 6)), 0, 255);
			// Assignment fields ride Sel4 (target index 0..96) — handled in syncEditorTableAssign.
			return;
		}
		grooves[curNumber][cdsClampi(curStepRow, 0, 15)] = cdsClampi(paramInt(poolParamId(0, 1)), 1, 15);
	}

	void syncEditor() {
		int scr = cdsClampi(paramInt(SCREEN_SELECTOR_PARAM), 0, 4);
		int trk = cdsClampi(paramInt(TRACK_SELECTOR_PARAM), 0, 3);
		int num = cdsClampi(paramInt(NUMBER_SELECTOR_PARAM), 0, 254);
		int sr = cdsClampi(paramInt(STEP_ROW_SELECTOR_PARAM), 0, 254);
		// Assignment selectors live on Sel4 (target) — Sel1 here is only used on Song/Chain screens;
		// on Table screen ASSIGN_TARGET uses Sel4 via poolField mapping below in quantities.
		if (scr != lastScreen || trk != lastTrack || num != lastNumber || sr != lastStepRow) {
			if (lastScreen >= 0) storePool();
			curScreen = scr; curTrack = trk; curNumber = num; curStepRow = sr;
			loadPool();
			snapshotPool();
		} else {
			storePool();
			snapshotPool();
		}
		lastScreen = scr; lastTrack = trk; lastNumber = num; lastStepRow = sr;
	}

	json_t* dataToJson() override {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		syncEditor();
		json_t* rootJ = json_object();
		json_t* songJ = json_array();
		for (int r = 0; r < 255; r++) {
			json_t* row = json_array();
			for (int t = 0; t < 4; t++) json_array_append_new(row, json_integer(song[r][t]));
			json_array_append_new(songJ, row);
		}
		json_object_set_new(rootJ, "song", songJ);
		json_t* chainsJ = json_array();
		for (int c = 0; c < 128; c++) {
			json_t* o = json_object();
			json_object_set_new(o, "length", json_integer(chains[c].length));
			json_t* ph = json_array(), * tr = json_array();
			for (int i = 0; i < 64; i++) {
				json_array_append_new(ph, json_integer(chains[c].phrases[i]));
				json_array_append_new(tr, json_integer(chains[c].transpose[i]));
			}
			json_object_set_new(o, "phrases", ph);
			json_object_set_new(o, "transpose", tr);
			json_array_append_new(chainsJ, o);
		}
		json_object_set_new(rootJ, "chains", chainsJ);
		json_t* phrasesJ = json_array();
		for (int p = 0; p < 255; p++) {
			json_t* steps = json_array();
			for (int s = 0; s < 16; s++) {
				auto& st = phrases[p][s];
				json_t* o = json_array();
				json_array_append_new(o, json_integer(st.note));
				json_array_append_new(o, json_integer(st.volume));
				json_array_append_new(o, json_integer(st.instrument));
				json_array_append_new(o, json_integer(st.cmd1));
				json_array_append_new(o, json_integer(st.val1));
				json_array_append_new(o, json_integer(st.cmd2));
				json_array_append_new(o, json_integer(st.val2));
				json_array_append_new(steps, o);
			}
			json_array_append_new(phrasesJ, steps);
		}
		json_object_set_new(rootJ, "phrases", phrasesJ);
		json_t* tablesJ = json_array();
		for (int t = 0; t < 32; t++) {
			json_t* rows = json_array();
			for (int r = 0; r < 16; r++) {
				auto& tr = tables[t][r];
				json_t* o = json_array();
				json_array_append_new(o, json_integer(tr.envByte));
				json_array_append_new(o, json_integer(tr.transpose));
				json_array_append_new(o, json_integer(tr.cmd1));
				json_array_append_new(o, json_integer(tr.val1));
				json_array_append_new(o, json_integer(tr.cmd2));
				json_array_append_new(o, json_integer(tr.val2));
				json_array_append_new(rows, o);
			}
			json_array_append_new(tablesJ, rows);
		}
		json_object_set_new(rootJ, "tables", tablesJ);
		json_t* groovesJ = json_array();
		for (int g = 0; g < 16; g++) {
			json_t* row = json_array();
			for (int s = 0; s < 16; s++) json_array_append_new(row, json_integer(grooves[g][s]));
			json_array_append_new(groovesJ, row);
		}
		json_object_set_new(rootJ, "grooves", groovesJ);
		json_t* assignJ = json_array();
		for (int t = 0; t < 3; t++) {
			json_t* row = json_array();
			for (int i = 0; i < 32; i++) json_array_append_new(row, json_integer(tableAssign[t][i]));
			json_array_append_new(assignJ, row);
		}
		json_object_set_new(rootJ, "tableAssign", assignJ);
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		Module::dataFromJson(rootJ);
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		for (int r = 0; r < 255; r++) for (int t = 0; t < 4; t++) song[r][t] = -1;
		for (auto& ch : chains) {
			ch.length = 1;
			for (int i = 0; i < 64; i++) { ch.phrases[i] = -1; ch.transpose[i] = 0; }
		}
		for (auto& pr : phrases) for (auto& st : pr) st = PatStep();
		for (auto& tb : tables) for (auto& tr : tb) tr = TableRow();
		for (int g = 0; g < 16; g++) for (int s = 0; s < 16; s++) grooves[g][s] = 6;
		for (int t = 0; t < 3; t++) for (int i = 0; i < 32; i++) tableAssign[t][i] = -1;
		if (rootJ) {
			auto arr = [&](const char* k) -> json_t* {
				json_t* v = json_object_get(rootJ, k);
				return (v && json_is_array(v)) ? v : nullptr;
			};
			auto numAt = [](json_t* a, size_t i, float dflt) {
				json_t* v = (a && json_is_array(a) && i < json_array_size(a)) ? json_array_get(a, i) : nullptr;
				return (v && json_is_number(v) && std::isfinite((float) json_number_value(v))) ? (float) json_number_value(v) : dflt;
			};
			if (json_t* songJ = arr("song"))
				for (int r = 0; r < 255 && r < (int) json_array_size(songJ); r++) {
					json_t* row = json_array_get(songJ, r);
					for (int t = 0; t < 4; t++) song[r][t] = (int16_t) cdsClampi((int) std::round(numAt(row, t, -1.f)), -1, 127);
				}
			if (json_t* chainsJ = arr("chains"))
				for (int c = 0; c < 128 && c < (int) json_array_size(chainsJ); c++) {
					json_t* o = json_array_get(chainsJ, c);
					if (!o || !json_is_object(o)) continue;
					json_t* lv = json_object_get(o, "length");
					if (lv && json_is_number(lv)) chains[c].length = cdsClampi((int) std::round(json_number_value(lv)), 1, 64);
					json_t* ph = json_object_get(o, "phrases");
					json_t* tr = json_object_get(o, "transpose");
					for (int i = 0; i < 64; i++) {
						chains[c].phrases[i] = (int16_t) cdsClampi((int) std::round(numAt(ph, i, -1.f)), -1, 254);
						chains[c].transpose[i] = (int8_t) cdsClampi((int) std::round(numAt(tr, i, 0.f)), -128, 127);
					}
				}
			if (json_t* phrasesJ = arr("phrases"))
				for (int p = 0; p < 255 && p < (int) json_array_size(phrasesJ); p++) {
					json_t* steps = json_array_get(phrasesJ, p);
					if (!steps || !json_is_array(steps)) continue;
					for (int s = 0; s < 16 && s < (int) json_array_size(steps); s++) {
						json_t* o = json_array_get(steps, s);
						if (!o || !json_is_array(o)) continue;
						PatStep& st = phrases[p][s];
						st.note = (int16_t) cdsClampi((int) std::round(numAt(o, 0, -1.f)), -2, 127);
						st.volume = (int8_t) cdsClampi((int) std::round(numAt(o, 1, -1.f)), -1, 100);
						st.instrument = (int8_t) cdsClampi((int) std::round(numAt(o, 2, -1.f)), -1, 31);
						st.cmd1 = (uint8_t) cdsClampi((int) std::round(numAt(o, 3, 0.f)), 0, 19);
						st.val1 = (uint8_t) cdsClampi((int) std::round(numAt(o, 4, 0.f)), 0, 255);
						st.cmd2 = (uint8_t) cdsClampi((int) std::round(numAt(o, 5, 0.f)), 0, 19);
						st.val2 = (uint8_t) cdsClampi((int) std::round(numAt(o, 6, 0.f)), 0, 255);
					}
				}
			if (json_t* tablesJ = arr("tables"))
				for (int t = 0; t < 32 && t < (int) json_array_size(tablesJ); t++) {
					json_t* rows = json_array_get(tablesJ, t);
					if (!rows || !json_is_array(rows)) continue;
					for (int r = 0; r < 16 && r < (int) json_array_size(rows); r++) {
						json_t* o = json_array_get(rows, r);
						if (!o || !json_is_array(o)) continue;
						TableRow& tr = tables[t][r];
						tr.envByte = (int8_t) cdsClampi((int) std::round(numAt(o, 0, -1.f)), -1, 255);
						tr.transpose = (int8_t) cdsClampi((int) std::round(numAt(o, 1, -128.f)), -128, 127);
						tr.cmd1 = (uint8_t) cdsClampi((int) std::round(numAt(o, 2, 0.f)), 0, 19);
						tr.val1 = (uint8_t) cdsClampi((int) std::round(numAt(o, 3, 0.f)), 0, 255);
						tr.cmd2 = (uint8_t) cdsClampi((int) std::round(numAt(o, 4, 0.f)), 0, 19);
						tr.val2 = (uint8_t) cdsClampi((int) std::round(numAt(o, 5, 0.f)), 0, 255);
					}
				}
			if (json_t* groovesJ = arr("grooves"))
				for (int g = 0; g < 16 && g < (int) json_array_size(groovesJ); g++) {
					json_t* row = json_array_get(groovesJ, g);
					for (int s = 0; s < 16; s++) grooves[g][s] = cdsClampi((int) std::round(numAt(row, (size_t) s, 6.f)), 1, 15);
				}
			if (json_t* assignJ = arr("tableAssign"))
				for (int t = 0; t < 3 && t < (int) json_array_size(assignJ); t++) {
					json_t* row = json_array_get(assignJ, t);
					for (int i = 0; i < 32; i++) tableAssign[t][i] = cdsClampi((int) std::round(numAt(row, (size_t) i, -1.f)), -1, 31);
				}
		}
		curScreen = cdsClampi(paramInt(SCREEN_SELECTOR_PARAM), 0, 4);
		curTrack = cdsClampi(paramInt(TRACK_SELECTOR_PARAM), 0, 3);
		curNumber = cdsClampi(paramInt(NUMBER_SELECTOR_PARAM), 0, 254);
		curStepRow = cdsClampi(paramInt(STEP_ROW_SELECTOR_PARAM), 0, 254);
		lastScreen = lastTrack = lastNumber = lastStepRow = -1;
		loadPool();
		snapshotPool();
	}

	// ---- Editing actions (called from context menus under history) ----
	int nextFreeChain() {
		for (int c = 0; c < 128; c++) {
			bool used = false;
			for (int r = 0; r < 255 && !used; r++) for (int t = 0; t < 4; t++) if (song[r][t] == c) used = true;
			if (!used) return c;
		}
		return -1;
	}
	int nextFreePhrase() {
		bool used[255] = {};
		for (int c = 0; c < 128; c++)
			for (int i = 0; i < chains[c].length; i++)
				if (chains[c].phrases[i] >= 0) used[chains[c].phrases[i]] = true;
		for (int p = 0; p < 255; p++) if (!used[p]) return p;
		return -1;
	}
	void cloneChainSlim() {
		if (curScreen != 1) return;
		int dst = nextFreeChain();
		if (dst < 0) return;
		chains[dst] = chains[curNumber];
	}
	void cloneChainDeep() {
		if (curScreen != 1) return;
		int dst = nextFreeChain();
		if (dst < 0) return;
		ChainData copy = chains[curNumber];
		for (int i = 0; i < copy.length; i++) {
			int src = copy.phrases[i];
			if (src < 0) continue;
			int np = nextFreePhrase();
			if (np < 0) break;
			std::memcpy(phrases[np], phrases[src], sizeof(phrases[np]));
			copy.phrases[i] = (int16_t) np;
		}
		chains[dst] = copy;
	}
	void clonePhrase() {
		if (curScreen != 2) return;
		int np = nextFreePhrase();
		if (np < 0) return;
		std::memcpy(phrases[np], phrases[curNumber], sizeof(phrases[np]));
	}
	void clearPhrase() {
		if (curScreen != 2) return;
		for (auto& st : phrases[curNumber]) st = PatStep();
	}
	void clearInstrumentColumn() {
		if (curScreen != 2) return;
		for (auto& st : phrases[curNumber]) st.instrument = -1;
	}
	void transposePhrase(int semis) {
		if (curScreen != 2) return;
		for (auto& st : phrases[curNumber])
			if (st.note >= 0) st.note = (int16_t) cdsClampi(st.note + semis, 0, 127);
	}
	void purgeUnused() {
		// Remap chains: keep only chains referenced from song.
		{
			int remap[128];
			for (int i = 0; i < 128; i++) remap[i] = -1;
			int next = 0;
			for (int r = 0; r < 255; r++)
				for (int t = 0; t < 4; t++) {
					int c = song[r][t];
					if (c >= 0 && remap[c] < 0) remap[c] = next++;
				}
			ChainData nc[128];
			for (int c = 0; c < 128; c++) nc[c] = ChainData();
			for (int c = 0; c < 128; c++) if (remap[c] >= 0) nc[remap[c]] = chains[c];
			for (int r = 0; r < 255; r++)
				for (int t = 0; t < 4; t++)
					if (song[r][t] >= 0) song[r][t] = (int16_t) remap[song[r][t]];
			for (int c = 0; c < 128; c++) chains[c] = nc[c];
		}
		// Remap phrases: keep only those referenced by surviving chains.
		{
			int remap[255];
			for (int i = 0; i < 255; i++) remap[i] = -1;
			int next = 0;
			for (int c = 0; c < 128; c++)
				for (int i = 0; i < chains[c].length; i++) {
					int ph = chains[c].phrases[i];
					if (ph >= 0 && remap[ph] < 0) remap[ph] = next++;
				}
			PatStep np_[255][16];
			for (int c = 0; c < 128; c++)
				for (int i = 0; i < chains[c].length; i++) {
					int ph = chains[c].phrases[i];
					chains[c].phrases[i] = ph >= 0 ? (int16_t) remap[ph] : (int16_t) -1;
				}
			for (int p = 0; p < 255; p++)
				if (remap[p] >= 0) std::memcpy(np_[remap[p]], phrases[p], sizeof(phrases[p]));
			for (int p = 0; p < 255; p++) std::memcpy(phrases[p], np_[p], sizeof(phrases[p]));
		}
		// Tables referenced via assignments or A commands survive; remapping
		// table ids is destructive to assignments, so only clear unreferenced
		// table contents in place (ids stable).
		bool tUsed[32] = {};
		for (int t = 0; t < 3; t++) for (int i = 0; i < 32; i++) if (tableAssign[t][i] >= 0) tUsed[tableAssign[t][i]] = true;
		auto scanCmds = [&](const PatStep* steps, int n) {
			for (int i = 0; i < n; i++) {
				if ((steps[i].cmd1 == 1 && steps[i].val1 < 32) || (steps[i].cmd1 == 1 && steps[i].val1 == 32)) {
					if (steps[i].val1 < 32) tUsed[steps[i].val1] = true;
				}
				if (steps[i].cmd2 == 1 && steps[i].val2 < 32) tUsed[steps[i].val2] = true;
			}
		};
		for (int p = 0; p < 255; p++) scanCmds(phrases[p], 16);
		for (int t = 0; t < 32; t++) if (!tUsed[t]) for (auto& tr : tables[t]) tr = TableRow();
	}
	// ---- Playback engine ----
	float rnd01() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng); }
	int trackGrooveParam(int t) { return PU1_GROOVE_PARAM + t * 4; }
	bool trackEnabled(int t) {
		bool anySolo = paramVal(PU1_SOLO_PARAM) > 0.5f || paramVal(PU2_SOLO_PARAM) > 0.5f ||
			paramVal(WAV_SOLO_PARAM) > 0.5f || paramVal(NOI_SOLO_PARAM) > 0.5f;
		bool muted = false, solo = false;
		switch (t) {
			case 0: muted = paramVal(PU1_MUTE_PARAM) > 0.5f; solo = paramVal(PU1_SOLO_PARAM) > 0.5f; break;
			case 1: muted = paramVal(PU2_MUTE_PARAM) > 0.5f; solo = paramVal(PU2_SOLO_PARAM) > 0.5f; break;
			case 2: muted = paramVal(WAV_MUTE_PARAM) > 0.5f; solo = paramVal(WAV_SOLO_PARAM) > 0.5f; break;
			default: muted = paramVal(NOI_MUTE_PARAM) > 0.5f; solo = paramVal(NOI_SOLO_PARAM) > 0.5f; break;
		}
		return anySolo ? solo : !muted;
	}
	int ticksForStep(int t, int step) {
		int g = cdsClampi(tp[t].groove, 0, 15);
		return cdsClampi(grooves[g][cdsClampi(step, 0, 15)], 1, 15);
	}
	void startTable(int t, int tableIdx) {
		TrackPlay& tp_ = tp[t];
		if (tableIdx < 0 || tableIdx >= 32) { tp_.activeTable = -1; return; }
		tp_.activeTable = tableIdx;
		tp_.tableRow = 0;
		tp_.tableTickInRow = 0;
		tp_.tableTranspose = 0;
	}
	void onsetNote(int t, int midiNote, float stepDurSamples) {
		TrackPlay& tp_ = tp[t];
		int q = quantizeNote(midiNote);
		tp_.baseMidi = (float) q;
		tp_.gateSamples = std::max(1, (int) std::round(stepDurSamples));
		tp_.bendSemi = 0.f;
		tp_.bendRate = 0.f;
		tp_.slideTicksLeft = 0;
		tp_.chordTick = 0;
		tp_.killTicksLeft = -1;
		tp_.envOverrideVol = -1;
	}
	void execCmd(int t, int cmd, int val, bool inTable) {
		TrackPlay& tp_ = tp[t];
		cmd = cdsClampi(cmd, 0, 19);
		val = cdsClampi(val, 0, 255);
		int hi = (val >> 4) & 15, lo = val & 15;
		if (cmd != 19 && cmd != 0) { tp_.lastCmd = cmd; tp_.lastVal = val; }
		switch (cmd) {
			case 0: break;
			case 1: // Table
				if (val == 32) tp_.activeTable = -1;
				else startTable(t, val);
				break;
			case 2: break; // Maybe handled pre-onset in executeStep
			case 3: // Chord
				tp_.chordX = hi; tp_.chordY = lo; tp_.chordTick = 0;
				break;
			case 4: break; // Delay handled pre-onset
			case 5: // Envelope
				if (t == 2) {
					tp_.vol = cdsClampf((float) std::min(val, 3) / 3.f, 0.f, 1.f);
				} else {
					tp_.envOverrideVol = hi;
					tp_.envDir = lo == 0 || lo == 8 ? 0 : (lo < 8 ? -1 : 1);
					tp_.envSpeed = lo == 0 || lo == 8 ? 0 : (lo < 8 ? lo : lo - 8);
					tp_.envTimer = 0;
				}
				break;
			case 6: // Frame/Fine-Tune (pulse pitch offsets; wave frame has no CV mapping)
				if (t == 0 || t == 1) {
					int pu2t = hi >= 8 ? hi - 16 : hi;
					int fine = lo >= 8 ? lo - 16 : lo;
					tp_.frameFineSemi = (t == 1 ? (float) pu2t : 0.f) + (float) fine / 32.f;
				}
				break;
			case 7: tp_.groove = val & 15; break;
			case 8: // Hop
				if (inTable) {
					tp_.tableRow = lo;
					tp_.tableTickInRow = 0;
				} else {
					if (val == 0xFF) { tp_.hopKind = 3; }
					else if (val < 0x10) { tp_.hopKind = 1; tp_.hopStep = lo; }
					else { tp_.hopKind = 2; tp_.hopStep = lo; tp_.hopCount = hi + 1; }
				}
				break;
			case 9: tp_.killTicksLeft = val; if (val == 0) tp_.gateSamples = 0; break;
			case 10: { // Slide: glide to this step's note (target set in executeStep via slideTo before dispatch when note present)
				break;
			}
			case 11: { // Master Volume nibbles L/R
				auto applyNibble = [](float cur, int nib) {
					if (nib <= 7) return nib / 7.f;
					if (nib == 8 || nib == 12) return cur;
					return cdsClampf(cur + (nib < 12 ? (nib - 8) : -(nib - 12)) / 7.f, 0.f, 1.f);
				};
				masterVolL = applyNibble(masterVolL, hi);
				masterVolR = applyNibble(masterVolR, lo);
				break;
			}
			case 12: // Output (Pan)
				if ((val & 3) == 0) { tp_.pan = -1.f; tp_.panNone = false; }
				else if ((val & 3) == 1) { tp_.pan = 1.f; tp_.panNone = false; }
				else if ((val & 3) == 2) { tp_.pan = 0.f; tp_.panNone = false; }
				else tp_.panNone = true;
				break;
			case 13: // Pitch Bend: signed byte, semitones per step = val/16 (builder constant)
				tp_.bendRate = (float) (int8_t) val / 16.f;
				break;
			case 14: { // Retrigger/Resync
				int volNib = (val >> 4) & 15;
				tp_.retrigVolDelta = volNib == 0 ? 0.f : volNib < 8 ? volNib * 0.125f : -(volNib - 8) * 0.125f;
				tp_.retrigTicks = CDS_RETRIG_TICKS[lo];
				tp_.retrigCount = 0;
				tp_.retrigActive = tp_.retrigTicks > 0;
				break;
			}
			case 15: { // Sweep/Shape
				if (t == 0) {
					int pitchDig = hi >= 8 ? hi - 16 : hi;
					tp_.sweepSemiPerTick = (float) pitchDig * (float)(lo + 1) / 128.f;
				} else if (t == 3) {
					int pitchDig = hi >= 8 ? hi - 16 : hi;
					tp_.sweepSemiPerTick = (float) pitchDig * 0.25f; // semitones/step shape offset (builder constant)
				}
				break;
			}
			case 16: // Tempo (ignored while clock patched)
				if (!inputs[CLOCK_INPUT].isConnected())
					currentBpm = val < 40 ? 256 + val : val;
				break;
			case 17: // Vibrato
				tp_.vibSpeed = hi;
				tp_.vibDepth = CDS_VIB_DEPTH[lo];
				break;
			case 18: break; // Duty/Wave Frame: no CV mapping in this module (documented)
			case 19: { // Randomize: repeat last command with random digit additions
				int lc = tp_.lastCmd;
				if (lc != 0 && lc != 8 && lc != 7 && lc != 4 && lc != 19) {
					int lv = tp_.lastVal;
					int nhi = ((lv >> 4) & 15) + (hi > 0 ? (int) std::floor(rnd01() * (hi + 1)) : 0);
					int nlo = (lv & 15) + (lo > 0 ? (int) std::floor(rnd01() * (lo + 1)) : 0);
					execCmd(t, lc, cdsClampi((nhi << 4) | (nlo & 15), 0, 255), inTable);
				}
				break;
			}
		}
	}

	void executeStep(int t, const PatStep& st, float stepDurSamples, float tickDurSamples) {
		TrackPlay& tp_ = tp[t];
		tp_.stepMuted = false;
		if (st.note == -2) {
			tp_.gateSamples = 0;
			tp_.delayTicks = 0;
			tp_.pendingNote = -1000;
		}
		// Pre-scan Maybe (probability) and Delay.
		int delayTicks = 0;
		auto prescan = [&](int cmd, int val) {
			if (cmd == 2) {
				int probNib = (val >> 4) & 15;
				if (rnd01() >= probNib / 16.f) tp_.stepMuted = true;
			} else if (cmd == 4) {
				delayTicks = val & 15;
			}
		};
		prescan(st.cmd1, st.val1);
		prescan(st.cmd2, st.val2);
		if (st.volume >= 0) tp_.vol = st.volume / 100.f;
		float prevMidi = tp_.baseMidi;
		bool wantNote = st.note >= 0 && !tp_.stepMuted;
		if (wantNote) {
			if (delayTicks > 0) {
				tp_.pendingNote = st.note;
				tp_.delayTicks = delayTicks;
			} else {
				onsetNoteWithInstrument(t, st, stepDurSamples);
			}
		}
		// Slide target setup (before dispatch of Slide value stored in slideTo by Pitch Bend case slot reuse is avoided:
		// slide uses dedicated fields set here when a Slide command is present on this step).
		auto doCmd = [&](int cmd, int val) {
			if (cmd == 10 && st.note >= 0) {
				tp_.slideFrom = prevMidi;
				tp_.slideTo = (float) quantizeNote(st.note);
				tp_.slideTicksTotal = std::max(1, val);
				tp_.slideTicksLeft = tp_.slideTicksTotal;
			} else {
				execCmd(t, cmd, val, false);
			}
		};
		doCmd(st.cmd1, st.val1);
		doCmd(st.cmd2, st.val2);
		(void) tickDurSamples;
	}

	void onsetNoteWithInstrument(int t, const PatStep& st, float stepDurSamples) {
		TrackPlay& tp_ = tp[t];
		onsetNote(t, st.note, stepDurSamples);
		if (st.instrument >= 0) {
			tp_.curInstrument = st.instrument;
			tp_.trigSamples = std::max(1, (int) std::round(stepDurSamples / 6.f));
			int type = t == 2 ? 1 : t == 3 ? 2 : 0;
			int at = tableAssign[type][st.instrument];
			if (at >= 0) startTable(t, at);
		}
	}

	void loadChainAt(int t, int chainIdx) {
		TrackPlay& tp_ = tp[t];
		tp_.chainIdx = chainIdx;
		tp_.chainPos = 0;
		tp_.phraseDirect = false;
		tp_.stepPos = 0;
		tp_.tickInStep = 0;
		tp_.restSteps = 0;
		tp_.phraseIdx = -1;
		if (chainIdx >= 0 && chainIdx < 128 && chains[chainIdx].length > 0) {
			int ph = chains[chainIdx].phrases[0];
			tp_.phraseIdx = ph;
		}
	}
	void startPlayback() {
		for (int t = 0; t < 4; t++) {
			TrackPlay& tp_ = tp[t];
			{
				const int grooveIds[4] = {PU1_GROOVE_PARAM, PU2_GROOVE_PARAM, WAV_GROOVE_PARAM, NOI_GROOVE_PARAM};
				tp_.groove = cdsClampi(paramInt(grooveIds[t]), 0, 15);
			}
			tp_.activeTable = -1;
			tp_.bendSemi = 0.f;
			tp_.vibDepth = 0.f;
			tp_.slideTicksLeft = 0;
			tp_.retrigActive = false;
			tp_.queuedChain = -1;
			tp_.playing = true;
		}
		currentBpm = cdsClampi(paramInt(BPM_KNOB_PARAM), 40, 295);
		masterVolL = masterVolR = 1.f;
		if (curScreen == 0) {
			for (int t = 0; t < 4; t++) {
				tp[t].songRow = cdsClampi(curNumber, 0, 254);
				int c = song[tp[t].songRow][t];
				loadChainAt(t, c);
			}
		} else if (curScreen == 1) {
			for (int t = 0; t < 4; t++) {
				tp[t].songRow = 0;
				loadChainAt(t, t == curTrack ? cdsClampi(curNumber, 0, 127) : song[0][t]);
			}
		} else if (curScreen == 2) {
			for (int t = 0; t < 4; t++) {
				tp[t].songRow = 0;
				loadChainAt(t, song[0][t]);
			}
			TrackPlay& tp_ = tp[curTrack];
			tp_.phraseDirect = true;
			tp_.chainIdx = -2;
			tp_.phraseIdx = cdsClampi(curNumber, 0, 254);
			tp_.stepPos = cdsClampi(curStepRow, 0, 15);
			tp_.tickInStep = 0;
		} else {
			for (int t = 0; t < 4; t++) {
				tp[t].songRow = 0;
				loadChainAt(t, song[0][t]);
			}
		}
		// Execute first step immediately for phrase-direct/song starts at stepPos.
		for (int t = 0; t < 4; t++) {
			if (tp[t].phraseIdx >= 0) {
				float stepDur = 0.f;
				(void) stepDur;
			}
		}
	}

	void advancePhrase(int t) {
		TrackPlay& tp_ = tp[t];
		if (tp_.phraseDirect) {
			tp_.stepPos = (tp_.stepPos + 1) % 16;
			return;
		}
		if (tp_.chainIdx < 0) {
			// Resting on an empty song cell: count one phrase per row.
			if (++tp_.restSteps >= 16) {
				tp_.restSteps = 0;
				int nextRow = (tp_.songRow + 1) % 255;
				tp_.songRow = nextRow;
				loadChainAt(t, song[nextRow][t]);
			}
			return;
		}
		ChainData& ch = chains[tp_.chainIdx];
		tp_.chainPos++;
		if (tp_.chainPos >= ch.length) {
			if (tp_.queuedChain >= 0) {
				int qc = tp_.queuedChain;
				tp_.queuedChain = -1;
				loadChainAt(t, qc);
				return;
			}
			bool live = paramVal(LIVE_MODE_PARAM) > 0.5f;
			int nextRow = tp_.songRow + 1;
			if (live) {
				if (nextRow >= 255 || song[nextRow][t] < 0) {
					tp_.chainIdx = -1;
					tp_.phraseIdx = -1;
					tp_.restSteps = 0;
					return;
				}
			}
			tp_.songRow = nextRow % 255;
			loadChainAt(t, song[tp_.songRow][t]);
			return;
		}
		tp_.phraseIdx = ch.phrases[tp_.chainPos];
		tp_.stepPos = 0;
	}

	void tickTrack(int t, float tickDurSamples, float stepDurSamples) {
		TrackPlay& tp_ = tp[t];
		// Table tick processing
		if (tp_.activeTable >= 0) {
			TableRow& row = tables[tp_.activeTable][tp_.tableRow];
			if (row.envByte >= 0) {
				int amp = (row.envByte >> 4) & 15;
				tp_.envOverrideVol = amp;
			}
			tp_.tableTranspose = row.transpose == -128 ? 0 : row.transpose;
			execCmd(t, row.cmd1, row.val1, true);
			execCmd(t, row.cmd2, row.val2, true);
			int durTicks = row.envByte >= 0 ? (row.envByte & 15) : 1;
			if (durTicks == 15 && row.envByte >= 0) {
				// H-loop encoding: amp digit is the target row (handled by dur expiry below)
				tp_.tableTickInRow++;
				if (tp_.tableTickInRow >= 1) {
					tp_.tableRow = cdsClampi((row.envByte >> 4) & 15, 0, 15);
					tp_.tableTickInRow = 0;
				}
			} else {
				tp_.tableTickInRow++;
				if (tp_.tableTickInRow >= std::max(1, durTicks)) {
					tp_.tableTickInRow = 0;
					tp_.tableRow = (tp_.tableRow + 1) % 16;
				}
			}
		}
		// Delayed note
		if (tp_.delayTicks > 0) {
			if (--tp_.delayTicks == 0 && tp_.pendingNote >= 0) {
				PatStep tmp;
				tmp.note = (int16_t) tp_.pendingNote;
				tmp.instrument = -1;
				onsetNote(t, tmp.note, stepDurSamples);
				tp_.pendingNote = -1000;
			}
		}
		// Retrigger
		if (tp_.retrigActive && tp_.retrigTicks > 0) {
			if (++tp_.retrigCount >= tp_.retrigTicks) {
				tp_.retrigCount = 0;
				tp_.vol = cdsClampf(tp_.vol + tp_.retrigVolDelta, 0.f, 1.f);
				tp_.gateSamples = std::max(1, (int) std::round(stepDurSamples / (float) std::max(1, tp_.retrigTicks)));
			}
		}
		// Kill countdown
		if (tp_.killTicksLeft > 0 && --tp_.killTicksLeft == 0)
			tp_.gateSamples = 0;
		// Chord arpeggio tick
		tp_.chordTick++;
		// Vibrato phase (cycles per tick from speed nibble: builder constant)
		if (tp_.vibDepth > 0.f) {
			float cyclesPerTick = (float) (tp_.vibSpeed + 1) / 96.f;
			tp_.vibPhase += cyclesPerTick;
			tp_.vibPhase -= std::floor(tp_.vibPhase);
		}
		// Slide interpolation handled in pitch computation via slideTicksLeft
		if (tp_.slideTicksLeft > 0) tp_.slideTicksLeft--;
		// Pitch bend accumulates per step over this step's ticks
		{
			int ticksNow = ticksForStep(t, cdsClampi(tp_.stepPos, 0, 15));
			tp_.bendSemi += tp_.bendRate / (float) std::max(1, ticksNow);
		}
		// Envelope override stepping (per tick)
		if (tp_.envOverrideVol >= 0 && tp_.envSpeed > 0) {
			if (++tp_.envTimer >= tp_.envSpeed) {
				tp_.envTimer = 0;
				if (tp_.envDir > 0) tp_.envOverrideVol = std::min(15, tp_.envOverrideVol + 1);
				else if (tp_.envDir < 0) tp_.envOverrideVol = std::max(0, tp_.envOverrideVol - 1);
			}
		}
		(void) tickDurSamples;
	}

	void process(const ProcessArgs& args) override {
		std::lock_guard<std::recursive_mutex> lock(dataMutex);
		(void) paramVal(POSITION_STATUS_PARAM); // status-only display (quantity speaks positionText)
		float sr = args.sampleRate > 0.f ? args.sampleRate : 44100.f;
		syncEditor();
		bool run = paramVal(RUN_SWITCH_PARAM) > 0.5f;
		if (run && !wasRunning) startPlayback();
		wasRunning = run;
		if (!run) {
			positionText = "Stopped";
			for (int t = 0; t < 4; t++) {
				int base = t * 6;
				outputs[base + 1].setVoltage(0.f);
				outputs[base + 3].setVoltage(0.f);
			}
			return;
		}
		// Cue switches (edge -> queue chain at editor song row for that track)
		{
			const int cueIds[4] = {PU1_CUE_PARAM, PU2_CUE_PARAM, WAV_CUE_PARAM, NOI_CUE_PARAM};
			for (int t = 0; t < 4; t++) {
			bool cue = paramVal(cueIds[t]) > 0.5f;
			if (cue && !tp[t].prevCue) {
				int row = cdsClampi(curScreen == 0 ? curNumber : 0, 0, 254);
				tp[t].queuedChain = song[row][t];
				tp[t].songRow = row;
				if (tp[t].chainIdx < 0) loadChainAt(t, tp[t].queuedChain);
			}
			tp[t].prevCue = cue;
			}
		}
		// Clock / tempo
		bool clockConn = inputs[CLOCK_INPUT].isConnected();
		bool clockEdge = clockTrig.process(clockConn ? cdsSan(inputs[CLOCK_INPUT].getVoltage(0)) : 0.f);
		sinceClock += 1.0;
		if (clockEdge) {
			if (clockSeeded && sinceClock > 1.0)
				clockInterval = 0.7 * clockInterval + 0.3 * sinceClock;
			else if (!clockSeeded) clockSeeded = true;
			sinceClock = 0.0;
		}
		double tickSec = (clockConn && clockSeeded && clockInterval > 0.0)
			? (clockInterval / sr) / 6.0
			: (60.0 / currentBpm / 4.0) / 6.0;
		float tickSamples = std::max(1.f, (float) (tickSec * sr));

		for (int t = 0; t < 4; t++) {
			TrackPlay& tp_ = tp[t];
			if (!trackEnabled(t)) {
				continue;
			}
			tp_.tickAcc += 1.f;
			while (tp_.tickAcc >= tickSamples) {
				tp_.tickAcc -= tickSamples;
				// Step execution when entering a new step
				if (tp_.tickInStep == 0 && tp_.phraseIdx >= 0) {
					const PatStep& st = phrases[tp_.phraseIdx][cdsClampi(tp_.stepPos, 0, 15)];
					float stepDur = tickSamples * (float) ticksForStep(t, tp_.stepPos);
					executeStep(t, st, stepDur, tickSamples);
				}
				tickTrack(t, tickSamples, tickSamples * (float) ticksForStep(t, tp_.stepPos));
				tp_.tickInStep++;
				if (tp_.tickInStep >= ticksForStep(t, tp_.stepPos)) {
					tp_.tickInStep = 0;
					if (tp_.hopKind == 3) {
						tp_.hopKind = 0;
						tp_.playing = false;
						tp_.gateSamples = 0;
					} else if (tp_.hopKind == 1) {
						tp_.hopKind = 0;
						if (!tp_.phraseDirect && tp_.chainIdx >= 0) {
							advancePhrase(t);
							tp_.stepPos = tp_.hopStep;
						} else {
							tp_.stepPos = tp_.hopStep;
						}
					} else if (tp_.hopKind == 2) {
						tp_.stepPos = tp_.hopStep;
						if (--tp_.hopCount <= 0) tp_.hopKind = 0;
					} else {
						tp_.stepPos++;
						if (tp_.stepPos > 15) {
							tp_.stepPos = 0;
							advancePhrase(t);
						}
					}
				}
			}
		}

		// Outputs per track + countdowns
		for (int t = 0; t < 4; t++) {
			TrackPlay& tp_ = tp[t];
			if (tp_.gateSamples > 0) tp_.gateSamples--;
			if (tp_.trigSamples > 0) tp_.trigSamples--;
			float midiF = tp_.baseMidi + tp_.tableTranspose + tp_.bendSemi + tp_.frameFineSemi + tp_.sweepSemiPerTick;
			// Chord arpeggio offset (per tick cycle 0,x,y)
			if (tp_.chordX != 0 || tp_.chordY != 0) {
				int cyc = tp_.chordTick % 3;
				midiF += cyc == 1 ? tp_.chordX : cyc == 2 ? tp_.chordY : 0;
			}
			// Slide interpolation
			if (tp_.slideTicksTotal > 0 && tp_.slideTicksLeft >= 0) {
				float frac = tp_.slideTicksTotal > 0 ? 1.f - (float) tp_.slideTicksLeft / (float) tp_.slideTicksTotal : 1.f;
				midiF = tp_.slideFrom + (tp_.slideTo - tp_.slideFrom) * cdsClampf(frac, 0.f, 1.f);
			}
			// Vibrato
			if (tp_.vibDepth > 0.f)
				midiF += std::sin(6.28318530718f * tp_.vibPhase) * tp_.vibDepth;
			float pitchV = (midiF - 60.f) / 12.f;
			float envFac = tp_.envOverrideVol >= 0 ? (float) tp_.envOverrideVol / 15.f : 1.f;
			float volV = tp_.vol * envFac;
			if (tp_.panNone) volV = 0.f;
			int base = t * 6;
			outputs[base + 0].setVoltage(cdsSan(pitchV));
			outputs[base + 1].setVoltage((trackEnabled(t) && tp_.gateSamples > 0) ? 10.f : 0.f);
			outputs[base + 2].setVoltage(tp_.curInstrument >= 0 ? (float) tp_.curInstrument / 31.f * 10.f : 0.f);
			outputs[base + 3].setVoltage(tp_.trigSamples > 0 ? 10.f : 0.f);
			outputs[base + 4].setVoltage(cdsClampf(volV * 10.f, 0.f, 10.f));
			outputs[base + 5].setVoltage(cdsClampf(tp_.pan * 5.f, -5.f, 5.f));
			(void) sr;
		}
		// Position text from selected track
		{
			int t = curTrack;
			positionText = string::f("%s Block/track %d Step %d", "Playing", t + 1, tp[t].stepPos + 1);
			if (curScreen == 0) positionText = string::f("Song row %d", tp[t].songRow + 1);
			else if (curScreen == 1) positionText = string::f("Chain %d Row %d", tp[t].chainIdx + 1, tp[t].chainPos + 1);
			else if (curScreen == 2) positionText = string::f("Phrase %d Step %d", tp[t].phraseIdx + 1, tp[t].stepPos + 1);
		}
	}
};

static std::string cdsPoolDisplay(ChipDreamSeq* m, int field, float v) {
	if (!m || field == CS_NONE) return "Unused";
	auto iv = [&](float lo, float hi) { return cdsClampi((int) std::round(v), (int) lo, (int) hi); };
	switch (field) {
		case CS_CHAINSEL: {
			int c = iv(0, 128) - 1;
			return c < 0 ? "Empty" : string::f("Chain %d", c + 1);
		}
		case CS_PHRASESEL: {
			int p = iv(0, 255) - 1;
			return p < 0 ? "Empty" : string::f("Phrase %d", p + 1);
		}
		case CS_CHAINLEN: return string::f("%d phrases", iv(1, 64));
		case CS_INSTRSEL: {
			int i = iv(0, 32) - 1;
			return i < 0 ? "None" : string::f("Instrument %d", i + 1);
		}
		case CS_CMD1: case CS_CMD2: return CDS_CMD_NAMES[iv(0, 19)];
		case CS_VOLUME: {
			int vol = iv(-1, 100);
			return vol < 0 ? "None" : string::f("%d%%", vol);
		}
		case CS_VAL1: case CS_VAL2: return string::f("%d", iv(0, 255));
		case CS_NOTE: {
			int nv = iv(0, 74);
			if (nv == 0) return "Off";
			if (nv == 1) return "Cut";
			return cdsNoteName(nv - 2 + 36);
		}
		case CS_ENVVOL: return string::f("Amplitude %d", iv(0, 15));
		case CS_ENVDUR: {
			int d = iv(0, 15);
			return d == 15 ? "Loop (H)" : string::f("%d ticks", d);
		}
		case CS_TRANSPOSE: return string::f("%+d semitones", iv(-12, 12));
		case CS_TICKS: return string::f("%d ticks", iv(1, 15));
		case CS_ASSIGN_TARGET: {
			int tg = iv(0, 96);
			if (tg == 0) return "None";
			static const char* tn[3] = {"Pulse", "Wave", "Noise"};
			return string::f("%s %02d", tn[(tg - 1) / 32], (tg - 1) % 32 + 1);
		}
		case CS_ASSIGN_TABLE: {
			int tb = iv(0, 32) - 1;
			return tb < 0 ? "None" : string::f("Table %d", tb + 1);
		}
		default: return string::f("%d", iv(-100.f, 255.f));
	}
}

static std::string cdsPoolFieldLabel(int field, int kind, int slot) {
	switch (field) {
		case CS_CHAINSEL: return "Chain";
		case CS_PHRASESEL: return "Phrase";
		case CS_CHAINLEN: return "Chain length";
		case CS_INSTRSEL: return "Instrument";
		case CS_CMD1: return "Command 1";
		case CS_CMD2: return "Command 2";
		case CS_VOLUME: return "Volume";
		case CS_VAL1: return "Command 1 value";
		case CS_VAL2: return "Command 2 value";
		case CS_NOTE: return "Note";
		case CS_ENVVOL: return "Envelope volume";
		case CS_ENVDUR: return "Envelope duration";
		case CS_TRANSPOSE: return "Transpose";
		case CS_TICKS: return "Groove ticks";
		case CS_ASSIGN_TARGET: return "Assign target";
		case CS_ASSIGN_TABLE: return "Table";
		default: break;
	}
	if (kind == 1) return string::f("Editor selector %d (not applicable)", slot);
	if (kind == 2) return "Editor switch (not applicable)";
	return string::f("Editor control %d (not applicable)", slot);
}
std::string CDSPoolKnobQuantity::getLabel() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return string::f("Editor control %d", slot);
	int f = m->poolField(m->curScreen, 0, slot);
	return cdsPoolFieldLabel(f, 0, slot);
}
std::string CDSPoolSelectQuantity::getLabel() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return string::f("Editor selector %d", slot);
	int f = m->poolField(m->curScreen, 1, slot);
	return cdsPoolFieldLabel(f, 1, slot);
}
std::string CDSPoolSwitchQuantity::getLabel() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return "Editor switch";
	int f = m->poolField(m->curScreen, 2, 1);
	return cdsPoolFieldLabel(f, 2, 1);
}
std::string CDSPoolKnobQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return "Unused";
	int f = m->poolField(m->curScreen, 0, slot);
	if (f == CS_NONE) return "Unused";
	return cdsPoolDisplay(m, f, getValue());
}
std::string CDSPoolSelectQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return "Unused";
	int f = m->poolField(m->curScreen, 1, slot);
	if (f == CS_NONE) return "Unused";
	return cdsPoolDisplay(m, f, getValue());
}
void CDSPoolSelectQuantity::setDisplayValueString(std::string s) {
	float v = 0.f;
	if (cdsParseFloat(s, &v)) setValue(cdsClampf(v, minValue, maxValue));
}
std::string CDSPoolSwitchQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return "Unused";
	int f = m->poolField(m->curScreen, 2, 1);
	if (f == CS_NONE) return "Unused";
	return getValue() > 0.5f ? "On" : "Off";
}
std::string CDSNumberQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return "";
	int v = cdsClampi((int) std::round(cdsSan(getValue())), 0, 254);
	switch (m->curScreen) {
		case 0: return string::f("Song Row %d", v + 1);
		case 1: return string::f("Chain %d", v + 1);
		case 2: return string::f("Phrase %d", v + 1);
		case 3: return string::f("Table %d", v + 1);
		default: return string::f("Groove %d", cdsClampi(v, 0, 15) + 1);
	}
}
std::string CDSStepRowQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return "";
	int v = cdsClampi((int) std::round(cdsSan(getValue())), 0, 254);
	switch (m->curScreen) {
		case 0: return string::f("Song Row %d", v + 1);
		case 1: return string::f("Chain Row %d", cdsClampi(v, 0, 63) + 1);
		case 2: return string::f("Step %d", cdsClampi(v, 0, 15) + 1);
		case 3: return string::f("Table Row %d", cdsClampi(v, 0, 15) + 1);
		default: return string::f("Groove Step %d", cdsClampi(v, 0, 15) + 1);
	}
}
std::string CDSPositionQuantity::getDisplayValueString() {
	auto* m = dynamic_cast<ChipDreamSeq*>(module);
	if (!m) return "Stopped";
	std::lock_guard<std::recursive_mutex> lock(m->dataMutex);
	return m->positionText;
}

static void cdsWithHistory(ChipDreamSeq* m, std::function<void()> fn) {
	json_t* oldJ = m->toJson();
	fn();
	history::ModuleChange* h = new history::ModuleChange;
	h->name = "edit Chip Dream Seq";
	h->moduleId = m->id;
	h->oldModuleJ = oldJ;
	h->newModuleJ = m->toJson();
	APP->history->push(h);
}

struct ChipDreamSeqWidget : ModuleWidget {
	ChipDreamSeqWidget(ChipDreamSeq* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/ChipDreamSeq.svg")));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));

		// Strip y=38
		addParam(createParamCentered<CKSS>(Vec(40.f, 38.f), module, ChipDreamSeq::RUN_SWITCH_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(95.f, 38.f), module, ChipDreamSeq::BPM_KNOB_PARAM));
		addParam(createParamCentered<CKSS>(Vec(150.f, 38.f), module, ChipDreamSeq::LIVE_MODE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(205.f, 38.f), module, ChipDreamSeq::SCALE_SELECTOR_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(260.f, 38.f), module, ChipDreamSeq::ROOT_SELECTOR_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(315.f, 38.f), module, ChipDreamSeq::POSITION_STATUS_PARAM));

		// Track row y=72 (Mute/Solo/Cue/Groove per track)
		for (int t = 0; t < 4; t++) {
			float gx = 45.f + (float) t * 170.f;
			int base = ChipDreamSeq::PU1_MUTE_PARAM + t * 4;
			addParam(createParamCentered<CKSS>(Vec(gx, 72.f), module, base + 0));
			addParam(createParamCentered<CKSS>(Vec(gx + 35.f, 72.f), module, base + 1));
			addParam(createParamCentered<VCVButton>(Vec(gx + 70.f, 72.f), module, base + 2));
			addParam(createParamCentered<RoundBlackSnapKnob>(Vec(gx + 105.f, 72.f), module, base + 3));
		}

		// Editor selectors y=112
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(60.f, 112.f), module, ChipDreamSeq::SCREEN_SELECTOR_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(140.f, 112.f), module, ChipDreamSeq::TRACK_SELECTOR_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(230.f, 112.f), module, ChipDreamSeq::NUMBER_SELECTOR_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(320.f, 112.f), module, ChipDreamSeq::STEP_ROW_SELECTOR_PARAM));

		// Pool band y=152 (Select 1-4, Switch, Knobs 1-7)
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(45.f, 152.f), module, ChipDreamSeq::EDITOR_SELECT_1_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(97.f, 152.f), module, ChipDreamSeq::EDITOR_SELECT_2_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(149.f, 152.f), module, ChipDreamSeq::EDITOR_SELECT_3_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(201.f, 152.f), module, ChipDreamSeq::EDITOR_SELECT_4_PARAM));
		addParam(createParamCentered<CKSS>(Vec(253.f, 152.f), module, ChipDreamSeq::EDITOR_SWITCH_1_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(305.f, 152.f), module, ChipDreamSeq::EDITOR_KNOB_1_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(357.f, 152.f), module, ChipDreamSeq::EDITOR_KNOB_2_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(409.f, 152.f), module, ChipDreamSeq::EDITOR_KNOB_3_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(461.f, 152.f), module, ChipDreamSeq::EDITOR_KNOB_4_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(513.f, 152.f), module, ChipDreamSeq::EDITOR_KNOB_5_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(565.f, 152.f), module, ChipDreamSeq::EDITOR_KNOB_6_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(617.f, 152.f), module, ChipDreamSeq::EDITOR_KNOB_7_PARAM));

		// Jack row y=350: Clock, then per-track output groups
		addInput(createInputCentered<PJ301MPort>(Vec(35.f, 350.f), module, ChipDreamSeq::CLOCK_INPUT));
		for (int t = 0; t < 4; t++) {
			float gx = 62.f + (float) t * 162.f;
			int base = t * 6;
			addOutput(createOutputCentered<PJ301MPort>(Vec(gx, 350.f), module, base + 0));
			addOutput(createOutputCentered<PJ301MPort>(Vec(gx + 27.f, 350.f), module, base + 1));
			addOutput(createOutputCentered<PJ301MPort>(Vec(gx + 54.f, 350.f), module, base + 2));
			addOutput(createOutputCentered<PJ301MPort>(Vec(gx + 81.f, 350.f), module, base + 3));
			addOutput(createOutputCentered<PJ301MPort>(Vec(gx + 108.f, 350.f), module, base + 4));
			addOutput(createOutputCentered<PJ301MPort>(Vec(gx + 135.f, 350.f), module, base + 5));
		}
	}

		void onSelectKey(const SelectKeyEvent& e) override {
		if (warriorIsModuleMenuKey(e.key, e.mods, e.action)) {
			createContextMenu();
			e.consume(this);
			return;
		}
		ModuleWidget::onSelectKey(e);
	}
	void onHoverKey(const HoverKeyEvent& e) override {
		if (warriorIsModuleMenuKey(e.key, e.mods, e.action)) {
			createContextMenu();
			e.consume(this);
			return;
		}
		ModuleWidget::onHoverKey(e);
	}

void appendContextMenu(Menu* menu) override {
	try {
		auto* m = dynamic_cast<ChipDreamSeq*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Clone Chain (slim)", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				m->cloneChainSlim();
			});
		}));
		menu->addChild(createMenuItem("Clone Chain (deep)", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				m->cloneChainDeep();
			});
		}));
		menu->addChild(createMenuItem("Clone Phrase", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				m->clonePhrase();
			});
		}));
		menu->addChild(createMenuItem("Clear Phrase", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				m->clearPhrase();
			});
		}));
		menu->addChild(createMenuItem("Clear Instrument Column", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				m->clearInstrumentColumn();
			});
		}));
		menu->addChild(createSubmenuItem("Transpose Phrase", "", [=](Menu* sub) {
			for (int semis : {-12, -1, 1, 12}) {
				sub->addChild(createMenuItem(string::f("%+d semitones", semis), "", [=]() {
					cdsWithHistory(m, [=]() {
						std::lock_guard<std::recursive_mutex> l(m->dataMutex);
						m->transposePhrase(semis);
					});
				}));
			}
		}));
		menu->addChild(createMenuItem("Copy Phrase", "", [=]() {
			std::lock_guard<std::recursive_mutex> l(m->dataMutex);
			std::memcpy(m->clipPhrase, m->phrases[m->curNumber], sizeof(m->clipPhrase));
			m->hasClipPhrase = true;
			m->positionText = "Phrase copied";
		}));
		menu->addChild(createMenuItem("Paste Phrase", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				if (m->hasClipPhrase && m->curScreen == 2)
					std::memcpy(m->phrases[m->curNumber], m->clipPhrase, sizeof(m->clipPhrase));
			});
		}));
		menu->addChild(createMenuItem("Copy Step", "", [=]() {
			std::lock_guard<std::recursive_mutex> l(m->dataMutex);
			m->clipStep = m->phrases[m->curNumber][cdsClampi(m->curStepRow, 0, 15)];
			m->hasClipStep = true;
			m->positionText = "Step copied";
		}));
		menu->addChild(createMenuItem("Paste Step", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				if (m->hasClipStep && m->curScreen == 2)
					m->phrases[m->curNumber][cdsClampi(m->curStepRow, 0, 15)] = m->clipStep;
			});
		}));
		menu->addChild(createMenuItem("Purge Unused Chains/Phrases/Tables", "", [=]() {
			cdsWithHistory(m, [=]() {
				std::lock_guard<std::recursive_mutex> l(m->dataMutex);
				m->purgeUnused();
			});
		}));
		} catch (...) {
		// Never throw into Rack menu building (RackAccess catches exceptions).
	}
}
};

Model* modelChipDreamSeq = createModel<ChipDreamSeq, ChipDreamSeqWidget>("ChipDreamSeq");
