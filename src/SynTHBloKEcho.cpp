#include "plugin.hpp"
#include "OledUi.hpp"
#include "KnobTicks.hpp"
#include "JackLed.hpp"
#include "Echo_dsp.hpp"
#include "EchoLoopUi.hpp"
#include "Matrix8_ui.hpp"
#include "BoldFont.hpp"
#include "SongLink.hpp"
#include "NztSoftKey.hpp"
#define NZT_SOFT_KEYS
#include <atomic>

namespace {

const int kEchoLenN = 7, kEchoPanelSlots = 8, kEchoCols = 192, kEchoScope = 2048;
const float kEchoLoopSec = 60.f;
const char* const kEchoLenName[kEchoLenN] = {"FREE", "1 BT", "2 BT", "1 BAR", "2 BAR", "4 BAR", "8 BAR"};
const int kEchoLenBeats[kEchoLenN] = {0, 1, 2, 4, 8, 16, 32};

const char* const kEchoTypeName[ET_NUM] = {"CLASSIC", "2290", "2290 MOD", "ANALOG", "TAPE", "LO-FI",
                                           "DYNAMIC", "REVERSE", "PING-PONG", "SLAP", "CRYSTAL", "SPACE"};

struct EchoSub { const char* name; float a, b; };
const EchoSub kEchoSub[11] = {{"1/2", 2.f, 0.f}, {"1/4.", 1.5f, 0.f}, {"1/4", 1.f, 0.f}, {"1/4T", 2.f / 3.f, 0.f},
                              {"1/8.", 0.75f, 0.f}, {"1/8", 0.5f, 0.f}, {"1/8T", 1.f / 3.f, 0.f}, {"1/16", 0.25f, 0.f},
                              {"1/4+1/8.", 1.f, 0.75f}, {"1/4+1/8T", 1.f, 1.f / 3.f}, {"1/8.+1/16", 0.75f, 0.25f}};

const int kBanks = 7, kGenreN = 8;
const char* const kBankName[kBanks] = {"USER", "DRUMS", "SYNTH", "CINEMATIC", "DUB", "LO-FI", "RHYTHM"};
struct EchoGenre { const char* name; const char* cell; float v[8]; };
const EchoGenre kGenre[kBanks - 1][kGenreN] = {
    {{"HOUSE", "HOUSE", {1, 0.5f, 4, 0.30f, 0.30f, 0.55f, 0.00f, 0.10f}},
     {"TECHNO", "TECHNO", {3, 0.5f, 7, 0.35f, 0.25f, 0.45f, 0.10f, 0.15f}},
     {"HIP-HOP", "HIPHOP", {4, 0.5f, 6, 0.25f, 0.30f, 0.35f, 0.25f, 0.05f}},
     {"DRUM&BASS", "DNB", {8, 0.5f, 5, 0.30f, 0.25f, 0.60f, 0.00f, 0.10f}},
     {"DUB", "DUB", {11, 0.5f, 1, 0.50f, 0.35f, 0.40f, 0.20f, 0.30f}},
     {"TRAP", "TRAP", {6, 0.5f, 6, 0.30f, 0.30f, 0.65f, 0.00f, 0.10f}},
     {"BREAKBEAT", "BREAKS", {9, 0.45f, 7, 0.30f, 0.30f, 0.50f, 0.05f, 0.10f}},
     {"GARAGE", "GARAGE", {2, 0.36f, 6, 0.30f, 0.28f, 0.55f, 0.20f, 0.10f}}},
    {{"AMBIENT", "AMBNT", {10, 0.5f, 1, 0.60f, 0.45f, 0.60f, 0.30f, 0.50f}},
     {"SYNTHWAVE", "WAVE", {2, 0.5f, 4, 0.45f, 0.40f, 0.55f, 0.35f, 0.30f}},
     {"TRANCE", "TRANCE", {8, 0.5f, 4, 0.50f, 0.40f, 0.60f, 0.10f, 0.25f}},
     {"LEAD", "LEAD", {3, 0.5f, 2, 0.40f, 0.35f, 0.45f, 0.20f, 0.15f}},
     {"PAD", "PAD", {11, 0.5f, 0, 0.55f, 0.45f, 0.40f, 0.25f, 0.60f}},
     {"ARP", "ARP", {0, 0.5f, 10, 0.40f, 0.35f, 0.55f, 0.10f, 0.20f}},
     {"PLUCK", "PLUCK", {8, 0.43f, 5, 0.35f, 0.35f, 0.65f, 0.05f, 0.15f}},
     {"BASS", "BASS", {9, 0.35f, 5, 0.15f, 0.20f, 0.35f, 0.00f, 0.00f}}},
    {{"SHIMMER", "SHIMMR", {10, 0.62f, 1, 0.60f, 0.45f, 0.65f, 0.25f, 0.60f}},
     {"CATHEDRAL", "CATHDR", {11, 0.67f, 0, 0.55f, 0.40f, 0.45f, 0.20f, 0.75f}},
     {"GLACIER", "GLACIR", {2, 0.67f, 0, 0.60f, 0.40f, 0.70f, 0.45f, 0.50f}},
     {"DRONE", "DRONE", {4, 0.62f, 8, 0.62f, 0.45f, 0.35f, 0.40f, 0.55f}},
     {"SWELL", "SWELL", {7, 0.55f, 2, 0.45f, 0.50f, 0.50f, 0.15f, 0.45f}},
     {"STARFIELD", "STARS", {8, 0.55f, 3, 0.55f, 0.35f, 0.75f, 0.20f, 0.40f}},
     {"HORIZON", "HRZN", {3, 0.62f, 1, 0.55f, 0.40f, 0.30f, 0.30f, 0.45f}},
     {"TRAILER", "TRAILR", {6, 0.67f, 0, 0.55f, 0.50f, 0.40f, 0.10f, 0.65f}}},
    {{"SKANK", "SKANK", {4, 0.50f, 4, 0.50f, 0.40f, 0.40f, 0.25f, 0.15f}},
     {"STEPPERS", "STEPPR", {11, 0.55f, 2, 0.55f, 0.40f, 0.35f, 0.20f, 0.25f}},
     {"ROOTS", "ROOTS", {3, 0.62f, 1, 0.55f, 0.40f, 0.30f, 0.20f, 0.20f}},
     {"SIREN", "SIREN", {4, 0.43f, 5, 0.62f, 0.45f, 0.50f, 0.60f, 0.20f}},
     {"ROCKERS", "ROCKRS", {1, 0.48f, 3, 0.50f, 0.35f, 0.45f, 0.05f, 0.15f}},
     {"SPRING", "SPRING", {9, 0.55f, 2, 0.45f, 0.35f, 0.55f, 0.10f, 0.50f}},
     {"DUBSTEP", "DSTEP", {8, 0.36f, 6, 0.45f, 0.35f, 0.40f, 0.10f, 0.20f}},
     {"ECHO CHAMBER", "CHAMBR", {11, 0.62f, 9, 0.50f, 0.40f, 0.40f, 0.25f, 0.40f}}},
    {{"CASSETTE", "CASSET", {4, 0.50f, 4, 0.40f, 0.40f, 0.30f, 0.50f, 0.10f}},
     {"VHS", "VHS", {2, 0.43f, 5, 0.40f, 0.35f, 0.30f, 0.65f, 0.15f}},
     {"8-BIT", "8-BIT", {5, 0.43f, 5, 0.40f, 0.35f, 0.60f, 0.00f, 0.00f}},
     {"VINYL", "VINYL", {5, 0.55f, 2, 0.35f, 0.35f, 0.25f, 0.20f, 0.20f}},
     {"BUCKET BRIGADE", "BBD", {3, 0.48f, 3, 0.45f, 0.40f, 0.35f, 0.25f, 0.05f}},
     {"AM RADIO", "RADIO", {5, 0.31f, 7, 0.30f, 0.30f, 0.45f, 0.10f, 0.05f}},
     {"ROCKABILLY", "ROCKBL", {9, 0.62f, 2, 0.20f, 0.40f, 0.55f, 0.05f, 0.00f}},
     {"WORN TAPE", "WORN", {4, 0.62f, 1, 0.55f, 0.40f, 0.20f, 0.70f, 0.20f}}},
    {{"DOTTED 8TH", "DOTTED", {1, 0.50f, 4, 0.45f, 0.40f, 0.60f, 0.00f, 0.05f}},
     {"TRIPLET", "TRIPLT", {8, 0.36f, 6, 0.45f, 0.35f, 0.55f, 0.00f, 0.05f}},
     {"CASCADE", "CASCAD", {0, 0.50f, 10, 0.45f, 0.40f, 0.55f, 0.05f, 0.10f}},
     {"GALLOP", "GALLOP", {1, 0.55f, 8, 0.40f, 0.40f, 0.55f, 0.00f, 0.05f}},
     {"SHUFFLE", "SHUFFL", {3, 0.55f, 9, 0.40f, 0.35f, 0.45f, 0.10f, 0.05f}},
     {"16TH ROLL", "ROLL", {6, 0.31f, 7, 0.50f, 0.40f, 0.55f, 0.00f, 0.05f}},
     {"WIDE PING", "WIDE", {8, 0.55f, 2, 0.50f, 0.40f, 0.60f, 0.10f, 0.15f}},
     {"QUARTER TRIPLET", "QTR-T", {0, 0.48f, 3, 0.45f, 0.40f, 0.50f, 0.05f, 0.10f}}}};

const char* const kClockDivName[3] = {"1/16 (MTX steps)", "1/8", "1/4 (beats)"};

struct EchoLenQuantity : ParamQuantity {
    std::string getDisplayValueString() override;
};
const float kTempoFree = 39.f;
struct EchoTempoQuantity : ParamQuantity {
    std::string getDisplayValueString() override {
        float v = getValue();
        return v < kTempoFree + 0.5f ? "Free (the TIME knob)" : string::f("%.0f BPM", v);
    }
};
}

struct SynTHBloKEcho : Module, songlink::Member {
    enum ParamId { TYPE_PARAM, TIME_PARAM, SUBDIV_PARAM, FEEDBACK_PARAM, LEVEL_PARAM, TONE_PARAM, MOD_PARAM, SPACE_PARAM,
                   LOOP_LEVEL_PARAM, TAP_PARAM, FREEZE_PARAM, KILLDRY_PARAM, ON_PARAM,
                   REC_PARAM, PLAY_PARAM, ONCE_PARAM, UNDO_PARAM, CLEAR_PARAM, QUANT_PARAM, PREFX_PARAM,
                   STORE_PARAM, ENUMS(SLOT_PARAM, 6), LEN_PARAM, LENDN_PARAM, LENUP_PARAM, BANK_PARAM, MASTER_PARAM, LENKNOB_PARAM, COUNTIN_PARAM, PAGE_PARAM,
                   ENUMS(SLOT2_PARAM, 5),
                   TEMPO_PARAM,
                   STRIP_PARAM, ECHOLOOP_PARAM, PAD_MODE_PARAM, CHOP_PARAM, RUN_PARAM, RESET_PARAM, RUNBTN_PARAM,
                   ENUMS(PAD_PARAM, 8), PARAMS_LEN };
    enum InputId { IN_L_INPUT, IN_R_INPUT, CLOCK_INPUT, TAP_INPUT, FREEZE_INPUT, BYPASS_INPUT,
                   REC_INPUT, PLAY_INPUT, ONCE_INPUT, UNDO_INPUT, CLEAR_INPUT, RUN_INPUT, RESET_INPUT, INPUTS_LEN };
    enum OutputId { OUT_L_OUTPUT, OUT_R_OUTPUT, OUTPUTS_LEN };
    enum LightId { LIGHTS_LEN };
    static const int kPresetN = 8;
    static const int kSlots = 11;
    static int slotParam(int s) { return s < 6 ? SLOT_PARAM + s : SLOT2_PARAM + s - 6; }

    EchoEngine echo;
    EchoLooper looper;
    M8Reverb space;
    dsp::SchmittTrigger clockTrig, trig[6];
    bool btnPrev[8] = {}, slotPrev[kSlots] = {};
    float slots[kSlots][kPresetN] = {};
    bool slotUsed[kSlots] = {};
    bool slotMine[kSlots] = {};
    int curSlot = -1, curBank = 0;
    float slotLit[kSlots] = {};
    float drumSm = 0.f, duckEnv = 0.f, hpL = 0.f, hpR = 0.f;

    int curType = ET_CLASSIC;
    float typeGain = 1.f;
    int clockDiv = 0, clockCount = 0;
    float sinceClock = 10.f, clockPeriod = 0.f, sinceBeatClk = 10.f, clkBeat = 0.f;
    float sinceTap = 10.f, tapBeat = 0.f, tapKnob = 0.f, tapIv[3] = {};
    int tapN = 0;
    bool tapActive = false, trails = true;
    float beatPhase = 0.f, tapFlash = 0.f, recFlash = 0.f, playFlash = 0.f, onceFlash = 0.f, blink = 0.f;
    float masterSm = 1.26f;
    float onSm = 1.f, drySm = 1.f, freezeSm = 0.f, levelSm = 0.5f, spaceSm = 0.f, loopSm = 1.f;
    int barPos = 0;
    float timeNow = 0.375f, beatNow = 0.f;
    int source = 0;
    bool onNow = true, freezeNow = false;

    bool freeTime = false, slotFree[kSlots] = {};
    float timeSeen = -1.f, subSeen = -1.f;

    bool running = true, wasPlaying = false, restartReq = false, replacing = false, takeClosed = false;
    float resetFlash = 0.f, listenSm = 0.f, gateSm = 1.f, inPk = 0.f, fbL = 0.f, fbR = 0.f;
    dsp::SchmittTrigger runTrig, rstTrig, rstBtnTrig;
    bool padPrev[8] = {};
    int pend = -1, gateOff = 0, accent = 0, prevSt = 0, swapsSeen = 0, takeGen = 0;
    bool stereo = false, uStereo = false;
    int ghost = 0, rollStart = 0, rollLen = 0;
    bool chopped = false;
    std::atomic<int> presetReq{-1};
    int view = 0;
    float echoPk[kEchoCols] = {};
    int echoCol = -1;
    float echoPos = 0.f, rollPhase = 0.f;
    float scope[2][kEchoScope] = {};
    std::atomic<int> scopeW{0};
    enum { kKeyN = 5 };
    int savedKey[kKeyN] = {-1, -1, -1, -1, -1};
    int loadPlay = -1;
    bool audioLoaded = false, playRestored = false;

    SynTHBloKEcho() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        songlink::join(this, this, "ECHO", kGenreN, true);
        configSwitch(TYPE_PARAM, 0.f, ET_NUM - 1, ET_CLASSIC, "Delay type",
                     {"CLASSIC (MTX ping-pong)", "2290 (clean digital)", "2290 MOD (chorused)", "ANALOG (BBD)", "TAPE (wow, flutter)",
                      "LO-FI (crushed)", "DYNAMIC (ducking)", "REVERSE", "PING-PONG", "SLAP (20-300 ms)", "CRYSTAL (octave shimmer)",
                      "SPACE (multi-head echo + reverb)"});
        configParam(TIME_PARAM, 0.f, 1.f, 0.5f, "Delay time (turn it: free time, turn SUBDIV: back to the tempo; SLAP: 20-300 ms)", " ms", 350.f, 20.f);
        std::vector<std::string> subs;
        for (const EchoSub& s : kEchoSub) subs.push_back(s.name);
        configSwitch(SUBDIV_PARAM, 0.f, 10.f, 4.f, "Subdivision of the tempo (turn it: the delay follows the tempo)", subs);
        configParam(FEEDBACK_PARAM, 0.f, 1.f, 0.5f, "Feedback (repeats)", "%", 0.f, 100.f);
        configParam(LEVEL_PARAM, 0.f, 1.f, 0.5f, "Delay mix (echo level; dry stays at unity)", "%", 0.f, 100.f);
        configParam(TONE_PARAM, 0.f, 1.f, 0.5f, "Tone (dark - bright)", "%", 0.f, 100.f);
        configParam(MOD_PARAM, 0.f, 1.f, 0.f, "Modulation", "%", 0.f, 100.f);
        configParam(SPACE_PARAM, 0.f, 1.f, 0.f, "Space (reverb on the repeats)", "%", 0.f, 100.f);
        configParam(LOOP_LEVEL_PARAM, 0.f, 1.f, 1.f, "Loop level", "%", 0.f, 100.f);
        configButton(TAP_PARAM, "Tap tempo");
        configSwitch(FREEZE_PARAM, 0.f, 1.f, 0.f, "Freeze (hold the repeats)", {"Off", "On"});
        configSwitch(KILLDRY_PARAM, 0.f, 1.f, 0.f, "Kill dry (wet only: no dry input at the output)", {"Off", "On"});
        configSwitch(ON_PARAM, 0.f, 1.f, 1.f, "Delay", {"Bypass", "On"});
        configButton(REC_PARAM, "Loop: record / replace (from the top of the loop)");
        configButton(PLAY_PARAM, "Loop: play / stop");
        configButton(ONCE_PARAM, "Loop: play once");
        configButton(UNDO_PARAM, "Loop: undo / redo the last replace");
        configButton(CLEAR_PARAM, "Loop: clear");
        configParam(QUANT_PARAM, 0.f, 2.f, 1.f, "(not used: the looper always works to the beat)");
        configSwitch(PREFX_PARAM, 0.f, 1.f, 0.f, "Looper position (loop > echo)", {"The loop is not echoed", "The loop goes through the delay"});
        configSwitch(STORE_PARAM, 0.f, 1.f, 0.f, "Store (then click a preset slot)", {"Off", "On"});
        for (int i = 0; i < kSlots; i++) configButton(slotParam(i), string::f("Preset U%d (click: load; STORE lit: save)", i + 1));
        configParam<EchoLenQuantity>(LEN_PARAM, 0.f, 256.f, 0.f, "Record length (with a clock; free: until REC again)");
        getParamQuantity(LEN_PARAM)->snapEnabled = true;
        configButton(LENDN_PARAM, "(not used)");
        configButton(LENUP_PARAM, "(not used)");
        configParam(MASTER_PARAM, 0.f, 2.f, 1.26f, "Master output (OUT L / R)", " dB", -10.f, 20.f);
        configParam(LENKNOB_PARAM, 0.f, 1.f, 1.f, "(not used)");
        configSwitch(BANK_PARAM, 0.f, kBanks - 1, 0.f, "Preset bank",
                     {"User (STORE saves here)", "Drums (genre presets; repeats tucked under the beat)", "Synth (genre presets)",
                      "Cinematic (ambient)", "Dub (reggae)", "Lo-fi (vintage)", "Rhythm (ping, dotted, triplets)"});
        configParam<EchoTempoQuantity>(TEMPO_PARAM, kTempoFree, 240.f, 120.f, "Tempo (with no clock)");
        getParamQuantity(TEMPO_PARAM)->snapEnabled = true;
        configSwitch(COUNTIN_PARAM, 0.f, 4.f, 0.f, "Count-in before a new take (with a clock)",
                     {"Off (starts on the next beat)", "1 beat", "2 beats", "3 beats", "4 beats"});
        configSwitch(PAGE_PARAM, 0.f, kBanks, 0.f, "(not used)",
                     {"Classics", "User", "Drums", "Synth", "Cinematic", "Dub", "Lo-fi", "Rhythm"});
        configSwitch(STRIP_PARAM, 0.f, 1.f, 1.f, "Loop monitor", {"MON: hear the input, the loop silent", "LVL: hear the loop"});
        configSwitch(ECHOLOOP_PARAM, 0.f, 1.f, 1.f, "Echo > loop", {"The loop records the input only", "The loop records the echo too"});
        configSwitch(PAD_MODE_PARAM, 0.f, 1.f, 0.f, "Pads",
                     {"JUMP: a pad plays from that eighth", "GATE: a pad gates that eighth on / off (right-click: accent)"});
        configParam(CHOP_PARAM, 1.f, 8.f, 8.f, "Chop: the loop repeats this many eighths from where it plays (8: whole)", "/8");
        getParamQuantity(CHOP_PARAM)->snapEnabled = true;
        configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Run: stop / start the loop (a trigger at RUN toggles it)", {"Stopped", "Running"});
        configButton(RESET_PARAM, "Reset: the loop from the top (a trigger at RESET does too)");
        configButton(RUNBTN_PARAM, "Run: press to start / stop");
        for (int i = 0; i < 8; i++) configButton(PAD_PARAM + i, string::f("Pad: eighth %d of the loop", i + 1));
        for (int i = STRIP_PARAM; i < PARAMS_LEN; i++) getParamQuantity(i)->randomizeEnabled = false;
        getParamQuantity(RUNBTN_PARAM)->resetEnabled = false;
        for (int id : {FREEZE_PARAM, KILLDRY_PARAM, ON_PARAM, QUANT_PARAM, PREFX_PARAM, STORE_PARAM, TYPE_PARAM, LEN_PARAM, BANK_PARAM, LENKNOB_PARAM, COUNTIN_PARAM, PAGE_PARAM, TEMPO_PARAM})
            getParamQuantity(id)->randomizeEnabled = false;
        configInput(IN_L_INPUT, "Left / mono");
        configInput(IN_R_INPUT, "Right (normalled to left)");
        configInput(CLOCK_INPUT, "Clock (sets the time with SUBDIV)");
        configInput(TAP_INPUT, "Tap tempo trigger");
        configInput(FREEZE_INPUT, "Freeze gate");
        configInput(BYPASS_INPUT, "Bypass gate");
        configInput(REC_INPUT, "Loop record / replace trigger");
        configInput(PLAY_INPUT, "Loop play / stop trigger");
        configInput(ONCE_INPUT, "Loop play once trigger");
        configInput(UNDO_INPUT, "Loop undo / redo trigger");
        configInput(CLEAR_INPUT, "Loop clear trigger");
        configInput(RUN_INPUT, "Run (trigger: stops / starts the loop)");
        configInput(RESET_INPUT, "Reset (trigger: the loop from the top)");
        configOutput(OUT_L_OUTPUT, "Left");
        configOutput(OUT_R_OUTPUT, "Right");
        configBypass(IN_L_INPUT, OUT_L_OUTPUT);
        configBypass(IN_R_INPUT, OUT_R_OUTPUT);

        static const float kFactory[][kPresetN] = {
            {ET_2290, 0.5f, 2, 0.4f, 0.5f, 0.55f, 0.f, 0.f},     {ET_TAPE, 0.5f, 4, 0.45f, 0.55f, 0.45f, 0.3f, 0.1f},
            {ET_ANALOG, 0.5f, 5, 0.55f, 0.5f, 0.4f, 0.2f, 0.f},  {ET_REVERSE, 0.5f, 2, 0.35f, 0.6f, 0.5f, 0.f, 0.2f},
            {ET_CRYSTAL, 0.5f, 1, 0.6f, 0.45f, 0.6f, 0.2f, 0.4f}, {ET_SPACE, 0.5f, 4, 0.5f, 0.5f, 0.45f, 0.3f, 0.3f}};
        static const int kFactoryN = sizeof(kFactory) / sizeof(kFactory[0]);
        for (int s = 0; s < kFactoryN; s++) {
            for (int i = 0; i < kPresetN; i++) slots[s][i] = kFactory[s][i];
            slotUsed[s] = true;
        }
        looper.init(APP->engine->getSampleRate(), kEchoLoopSec);
        looper.replace = true;
    }

    ~SynTHBloKEcho() { songlink::leave(this); }
    void songDoLoop(int a) override {
        if (a != 3) { echoloop::songAction(looper, a); return; }
        if (looper.st != EchoLooper::REC && looper.arm != EchoLooper::A_REC) act(0);
    }
    int songPatternNow() override { return curBank == bank() && curSlot < kGenreN ? curSlot : -1; }
    void songSetPattern(int p) override { loadSlot(clamp(p, 0, kGenreN - 1)); }

    void onSampleRateChange(const SampleRateChangeEvent& e) override {
        if (e.sampleRate == looper.sr) return;
        echoloop::reinit(looper, e.sampleRate, kEchoLoopSec);
        loopMoved();
    }

    void onReset() override {
        looper.clear();
        curSlot = -1;
        tapActive = false;
        freeTime = false; timeSeen = subSeen = -1.f;
        pend = -1; gateOff = accent = 0; view = 0;
        loopMoved();
    }

    void loopMoved() {
        pend = -1; chopped = false; ghost = looper.pos; prevSt = looper.st; swapsSeen = looper.swaps;
        replacing = takeClosed = false;
        takeGen++;
    }
    int playLen() const { return looper.playLen > 0 ? std::min(looper.playLen, looper.len) : looper.len; }
    bool hearIn() { return params[STRIP_PARAM].getValue() < 0.5f; }
    bool gateMode() { return params[PAD_MODE_PARAM].getValue() > 0.5f; }
    void gatePad(int c, bool acc) {
        const int bit = 1 << c;
        if (!acc) {
            gateOff ^= bit;
            if (gateOff & bit) accent &= ~bit;
        } else {
            accent ^= bit;
            if (accent & bit) gateOff &= ~bit;
        }
    }
    bool movable() const {
        return looper.len > 0 && (looper.st == EchoLooper::PLAY || looper.st == EchoLooper::ONCE || looper.st == EchoLooper::STOP);
    }
    void chopAnchor() { ghost = looper.pos; chopped = false; }
    void jumpTo(int c) {
        EchoLooper& lp = looper;
        const int L = playLen();
        if (L <= 0) return;
        if (lp.locked && lp.beats > 0 && lp.beatLen > 0.0) {
            int b = c * std::max(1, lp.loopBeats) / 8;
            lp.beatIdx = b;
            lp.jump(std::min(L - 1, (int)std::llround(b * lp.beatLen)));
        } else lp.jump((int)((int64_t)c * L / 8));
        if (lp.st == EchoLooper::STOP) { lp.st = EchoLooper::PLAY; lp.arm = EchoLooper::A_NONE; }
        chopAnchor();
    }
    void chopStep(int n) {
        EchoLooper& lp = looper;
        const int L = playLen();
        const bool want = n < 8 && L > 0 && (lp.st == EchoLooper::PLAY || lp.st == EchoLooper::ONCE);
        if (!want) {
            if (chopped && L > 0 && lp.playing() && lp.pos != ghost % L) lp.jump(ghost % L);
            chopped = false;
            return;
        }
        const int rl = std::max(1, (int)((int64_t)L * n / 8));
        if (!chopped || rl != rollLen) {
            ghost %= L;
            rollLen = rl;
            rollStart = std::min(ghost / rl * rl, L - rl);
            chopped = true;
        }
        const int to = rollStart + ((ghost - rollStart) % rl + rl) % rl;
        if (lp.pos != to) lp.jump(to);
    }
    void act(int b) {
        EchoLooper& lp = looper;
        switch (b) {
            case 0: {
                if (lp.st == EchoLooper::REC && lp.locked && lp.arm == EchoLooper::A_NONE && lp.curBeat > 0.f
                    && lp.sinceBeat <= 0.5f * lp.curBeat && lp.pos - lp.sinceBeat >= 0.5f * lp.curBeat) {
                    lp.arm = EchoLooper::A_CLOSE;
                    lp.fire(lp.sinceBeat);
                    break;
                }
                const bool starting = lp.st != EchoLooper::REC, cancel = lp.arm == EchoLooper::A_REC;
                if (starting && !cancel) {
                    if (lp.len > 0) {
                        replacing = lp.st != EchoLooper::STOP;
                        lp.resumeOld = replacing;
                        lp.st = EchoLooper::STOP;
                    }
                    pend = -1;
                    params[STRIP_PARAM].setValue(0.f);
                }
                lp.press(EchoLooper::B_REC);
                if (cancel) {
                    if (replacing && lp.st == EchoLooper::STOP) lp.press(EchoLooper::B_PLAY);
                    replacing = false;
                    takeClosed = true;
                }
                break;
            }
            case 1: lp.press(EchoLooper::B_PLAY); break;
            case 2: lp.press(EchoLooper::B_ONCE); break;
            case 3: lp.undo(); pend = -1; chopAnchor(); break;
            case 4: lp.clear(); pend = -1; takeClosed = true; break;
        }
    }

    std::string loopPath(const std::string& dir) { return system::join(dir, "echo.loop"); }
    void loopKey(int* k) const {
        const int v[kKeyN] = {takeGen, looper.len, looper.beats, looper.loopBeats, looper.playLen};
        std::copy(v, v + kKeyN, k);
    }
    void applyLoadPlay() {
        if (!audioLoaded || loadPlay < 0 || playRestored) return;
        if (loadPlay > 0 && looper.st == EchoLooper::STOP && params[RUN_PARAM].getValue() > 0.5f) looper.st = EchoLooper::PLAY;
        prevSt = looper.st;
        loadPlay = -1;
        playRestored = true;
    }
    void onAdd(const AddEvent& e) override {
        std::string dir;
        try { dir = getPatchStorageDirectory(); } catch (Exception&) { return; }
        if (echoloop::readFile(loopPath(dir), looper)) {
            loopMoved();
            loopKey(savedKey);
        }
        audioLoaded = true;
        applyLoadPlay();
    }
    void onSave(const SaveEvent& e) override {
        if (looper.st == EchoLooper::REC) return;
        int key[kKeyN];
        loopKey(key);
        if (std::equal(key, key + kKeyN, savedKey)) return;
        try {
            echoloop::writeFile(loopPath(looper.len > 0 ? createPatchStorageDirectory() : getPatchStorageDirectory()), looper);
            std::copy(key, key + kKeyN, savedKey);
        } catch (Exception&) {}
    }

    int bank() { return clamp((int)params[BANK_PARAM].getValue(), 0, kBanks - 1); }
    static int bankSlots(int b) { return b > 0 ? kGenreN : kSlots; }
    const float* preset(int b, int s) {
        if (s < 0 || s >= bankSlots(b)) return NULL;
        if (b > 0) return kGenre[b - 1][s].v;
        return slotUsed[s] ? slots[s] : NULL;
    }
    void loadPreset(int b, int s) {
        const float* v = preset(b, s);
        if (!v) return;
        for (int i = 0; i < kPresetN; i++) params[i].setValue(v[i]);
        if (tapActive) tapKnob = params[TIME_PARAM].getValue();
        curSlot = s; curBank = b;
        freeTime = b == 0 && slotFree[s];
        timeSeen = subSeen = -1.f;
        params[BANK_PARAM].setValue((float)b);
    }
    void loadSlot(int s) { loadPreset(bank(), s); }
    void storeSlot(int s) {
        for (int i = 0; i < kPresetN; i++) slots[s][i] = params[i].getValue();
        slotUsed[s] = slotMine[s] = true;
        slotFree[s] = freeTime;
        curSlot = s; curBank = 0;
        params[BANK_PARAM].setValue(0.f);
    }

    bool press(int btn, int param, int input) {
        bool b = params[param].getValue() > 0.5f;
        bool edge = b && !btnPrev[btn];
        btnPrev[btn] = b;
        if (input >= 0 && trig[btn].process(inputs[input].getVoltage(), 0.1f, 1.f)) edge = true;
        return edge;
    }

    void process(const ProcessArgs& args) override {
        const float sr = args.sampleRate, dt = args.sampleTime;
        auto smooth = [&](float& v, float target, float tau) { v += (target - v) * (1.f - std::exp(-dt / tau)); };
        const float songG = songPoll(dt);

        static const float kPpq[3] = {4.f, 2.f, 1.f};
        const int ppq = (int)kPpq[clockDiv];
        sinceClock += dt;
        bool clocked = inputs[CLOCK_INPUT].isConnected();
        bool clockEdge = false, pulseBeat = false, restart = false;
        sinceBeatClk += dt;
        if (clocked && clockTrig.process(inputs[CLOCK_INPUT].getVoltage(), 0.1f, 1.f)) {
            restart = sinceClock >= std::max(2.f, 3.f * clockPeriod);
            if (restart) clockCount = 0;
            if (sinceClock < 4.f) clockPeriod = sinceClock;
            sinceClock = 0.f;
            clockEdge = true;
            pulseBeat = clockCount % ppq == 0;
            if (pulseBeat) {
                if (!restart && sinceBeatClk < 8.f) clkBeat = sinceBeatClk;
                sinceBeatClk = 0.f;
                barPos = clockCount / ppq % 4;
            }
            clockCount++;
        }
        bool clockOn = clocked && clockPeriod > 0.f && sinceClock < std::max(2.f, 3.f * clockPeriod);
        bool tapped = false;
        if (press(0, TAP_PARAM, TAP_INPUT)) {
            if (sinceTap > 0.05f && sinceTap < 2.5f) {
                tapIv[tapN % 3] = sinceTap;
                tapN++;
                int n = std::min(tapN, 3);
                float sum = 0.f;
                for (int i = 0; i < n; i++) sum += tapIv[i];
                tapBeat = sum / n;
                tapActive = true;
                tapKnob = params[TIME_PARAM].getValue();
                beatPhase = 0.f;
                tapped = true;
            } else tapN = 0;
            sinceTap = 0.f;
        }
        sinceTap += dt;
        if (tapActive && std::fabs(params[TIME_PARAM].getValue() - tapKnob) > 0.01f) tapActive = false;
        float tempo = params[TEMPO_PARAM].getValue();
        bool internal = !clockOn && !tapActive && tempo >= kTempoFree + 0.5f;
        float beat = clockOn ? (clkBeat > 0.f ? clkBeat : clockPeriod * kPpq[clockDiv]) : tapActive ? tapBeat
                   : internal ? 60.f / tempo : 0.f;
        source = clockOn ? 2 : tapActive ? 1 : internal ? 3 : 0;
        beatNow = beat;

        int want = clamp((int)params[TYPE_PARAM].getValue(), 0, ET_NUM - 1);
        if (want != curType) { typeGain -= dt / 0.012f; if (typeGain <= 0.f) { typeGain = 0.f; curType = want; } }
        else typeGain = std::min(1.f, typeGain + dt / 0.012f);

        int sub = clamp((int)params[SUBDIV_PARAM].getValue(), 0, 10);
        float kv = params[TIME_PARAM].getValue();
        if (timeSeen < 0.f) { timeSeen = kv; subSeen = (float)sub; }
        if ((float)sub != subSeen) { freeTime = false; timeSeen = kv; subSeen = (float)sub; }
        else if (std::fabs(kv - timeSeen) > 0.002f) { timeSeen = kv; if (curType != ET_SLAP && beat > 0.f) freeTime = true; }
        float T, T2 = 0.f;
        if (curType == ET_SLAP) T = 0.02f * std::pow(15.f, kv);
        else if (beat > 0.f && !freeTime) {
            T = beat * kEchoSub[sub].a; T2 = beat * kEchoSub[sub].b;
            while (T > 7.f) { T *= 0.5f; T2 *= 0.5f; }
        } else {
            T = 0.02f * std::pow(350.f, kv);
            if (kEchoSub[sub].b > 0.f) T2 = T * kEchoSub[sub].b / kEchoSub[sub].a;
        }
        timeNow = T;

        bool kick = false;
        if (runTrig.process(inputs[RUN_INPUT].getVoltage(), 0.1f, 1.f)) params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        if (params[RUNBTN_PARAM].getValue() > 0.5f) {
            if (!btnPrev[6]) params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
            btnPrev[6] = true;
        } else btnPrev[6] = false;
        const bool run = params[RUN_PARAM].getValue() > 0.5f, runStart = run && !running;
        if (!run && running) {
            wasPlaying = looper.playing() && looper.arm != EchoLooper::A_STOP;
            if (looper.arm == EchoLooper::A_PLAY || looper.arm == EchoLooper::A_ONCE || looper.arm == EchoLooper::A_STOP) looper.arm = EchoLooper::A_NONE;
            if (looper.playing()) looper.st = EchoLooper::STOP;
            pend = -1;
        }
        running = run;
        if (runStart) kick = true;
        if (rstTrig.process(inputs[RESET_INPUT].getVoltage(), 0.1f, 1.f) | rstBtnTrig.process(params[RESET_PARAM].getValue())) {
            resetFlash = 0.15f;
            kick = restartReq = true;
            clockCount = 0;
            pend = -1;
            if (!looper.locked && looper.len > 0 && looper.st != EchoLooper::REC) { looper.jump(0); looper.beatIdx = 0; chopAnchor(); }
        }
        resetFlash = std::max(0.f, resetFlash - dt);

        float period = beat > 0.f ? beat : T;
        bool beatEdge = false;
        if (clockOn) beatEdge = clockEdge && pulseBeat;
        else if (tapped) { beatEdge = true; barPos = 0; }
        else if (kick && beat > 0.f) { beatPhase = 0.f; beatEdge = true; barPos = 0; }
        else {
            beatPhase += dt;
            if (beatPhase >= period) { beatPhase -= period; beatEdge = true; }
        }
        if (beatEdge) tapFlash = 0.06f;
        tapFlash -= dt;
        beatEdge = beatEdge && beat > 0.f;
        if (runStart) {
            if (wasPlaying && looper.len > 0 && looper.st == EchoLooper::STOP && looper.arm == EchoLooper::A_NONE) looper.press(EchoLooper::B_PLAY);
            wasPlaying = false;
        }

        const int grid = 1;
        bool gridEdge = false;
        if (beatEdge) { gridEdge = grid == 1 || barPos == 0; barPos = (barPos + 1) % 4; }
        looper.tempoBeat = beat > 0.f ? beat * sr : 0.f;
        looper.countIn = clamp((int)std::round(params[COUNTIN_PARAM].getValue()), 0, 4);
        looper.gridBeats = grid == 2 ? 4 : 1;
{
            const int p0 = looper.pos, x0 = looper.xf, xp0 = looper.xfPos;
            const bool wasChop = chopped;
            looper.sync(beatEdge, gridEdge, beat > 0.f ? beat * sr : 0.f, (restart || restartReq) && beatEdge);
            if (wasChop && looper.pos != p0 && (looper.st == EchoLooper::PLAY || looper.st == EchoLooper::ONCE)) {
                ghost = looper.pos;
                looper.pos = p0; looper.xf = x0; looper.xfPos = xp0;
            }
        }
        if (beatEdge || beat <= 0.f) restartReq = false;

        freezeNow = params[FREEZE_PARAM].getValue() > 0.5f || inputs[FREEZE_INPUT].getVoltage() > 1.f;
        onNow = params[ON_PARAM].getValue() > 0.5f && !(inputs[BYPASS_INPUT].getVoltage() > 1.f);
        smooth(freezeSm, freezeNow ? 1.f : 0.f, 0.01f);
        smooth(onSm, onNow ? 1.f : 0.f, 0.01f);
        smooth(drySm, params[KILLDRY_PARAM].getValue() > 0.5f ? 0.f : 1.f, 0.01f);
        smooth(levelSm, params[LEVEL_PARAM].getValue(), 0.01f);
        smooth(spaceSm, params[SPACE_PARAM].getValue(), 0.01f);
        smooth(loopSm, params[LOOP_LEVEL_PARAM].getValue(), 0.01f);

        const bool storing = params[STORE_PARAM].getValue() > 0.5f;
        for (int s = 0; s < kSlots; s++) {
            bool b = params[slotParam(s)].getValue() > 0.5f;
            if (b && !slotPrev[s]) {
                if (storing) { storeSlot(s); params[STORE_PARAM].setValue(0.f); }
                else loadPreset(0, s);
            }
            slotPrev[s] = b;
            slotLit[s] = storing ? (blink < 0.125f ? 1.f : 0.f) : s == curSlot && curBank == 0 && bank() == 0 ? 1.f : 0.f;
        }
        const int pr = presetReq.exchange(-1);
        if (pr >= 0) loadPreset(clamp(pr / 16, 0, kBanks - 1), pr % 16);

        if (press(1, REC_PARAM, REC_INPUT)) act(0);
        if (press(2, PLAY_PARAM, PLAY_INPUT)) act(1);
        if (press(3, ONCE_PARAM, ONCE_INPUT)) act(2);
        if (press(4, UNDO_PARAM, UNDO_INPUT)) act(3);
        if (press(5, CLEAR_PARAM, CLEAR_INPUT)) act(4);
        for (int c = 0; c < 8; c++) {
            const bool b = params[PAD_PARAM + c].getValue() > 0.5f;
            if (b && !padPrev[c]) {
                if (gateMode()) gatePad(c, false);
                else if (movable()) {
                    if (looper.locked && looper.beats > 0) pend = pend == c ? -1 : c;
                    else jumpTo(c);
                }
            }
            padPrev[c] = b;
        }
        if (pend >= 0) {
            if (!movable() || !looper.locked) pend = -1;
            else if (beatEdge) { jumpTo(pend); pend = -1; }
        }
        looper.setLoopBeats(0);
        looper.recBeats = std::max(0, (int)std::round(params[LEN_PARAM].getValue()));
        float inL = inputs[IN_L_INPUT].getVoltage() / 5.f;
        float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltage() / 5.f : inL;
        inPk = std::max(std::max(std::fabs(inL), std::fabs(inR)), inPk * std::exp(-dt / 0.3f));
        const bool pre = params[PREFX_PARAM].getValue() > 0.5f, wetRec = params[ECHOLOOP_PARAM].getValue() > 0.5f;
        chopStep(clamp((int)std::round(params[CHOP_PARAM].getValue()), 1, 8));
        float lL = 0.f, lR = 0.f;
        auto loopOut = [&](float iL, float iR) {
            looper.process(iL, iR, lL, lR);
            const int L = playLen();
            if (chopped) ghost = L > 0 ? (ghost + 1) % L : 0;
            else ghost = looper.pos;
            float gt = 1.f;
            if (looper.playing() && L > 0) {
                const int gc = clamp((int)((int64_t)looper.pos * 8 / L), 0, 7);
                gt = (gateOff >> gc) & 1 ? 0.f : (accent >> gc) & 1 ? 2.f : 1.f;
            }
            if (prevSt == EchoLooper::REC && looper.st != EchoLooper::REC) gateSm = gt;
            smooth(gateSm, gt, 0.001f);
            smooth(listenSm, hearIn() && looper.st != EchoLooper::REC && prevSt != EchoLooper::REC ? 1.f : 0.f, 0.004f);
            const float g = loopSm * gateSm * (1.f - listenSm);
            lL *= g; lR *= g;
        };
        if (pre || !wetRec) {
            if (wetRec) loopOut(inL * drySm + fbL, inR * drySm + fbR);
            else loopOut(inL, inR);
        }
        const float eL = pre ? lL : 0.f, eR = pre ? lR : 0.f;

        EchoParams p;
        p.type = curType; p.time = T; p.time2 = T2;
        smooth(drumSm, bank() == 1 ? 1.f : 0.f, 0.02f);
        p.fb = std::min(params[FEEDBACK_PARAM].getValue(), 1.f - 0.35f * drumSm);
        p.tone = params[TONE_PARAM].getValue();
        p.mod = params[MOD_PARAM].getValue();
        p.freeze = freezeSm;
        float wL, wR, rl, rr;
        echo.process((inL + eL) * onSm, (inR + eR) * onSm, p, sr, wL, wR);
        wL *= typeGain; wR *= typeGain;
        space.process(wL, wR, sr, rl, rr);
        wL += rl * spaceSm; wR += rr * spaceSm;
        float wg = levelSm * (trails ? 1.f : onSm);
        wL *= wg; wR *= wg;
        {
            float lp = 1.f - std::exp(-2.f * (float)M_PI * 160.f * dt);
            hpL += (wL - hpL) * lp; hpR += (wR - hpR) * lp;
            float x = std::max(std::fabs(inL + eL), std::fabs(inR + eR));
            duckEnv += (x - duckEnv) * (1.f - std::exp(-dt / (x > duckEnv ? 0.002f : 0.15f)));
            if (drumSm > 1e-3f) {
                float duck = 1.f - 0.5f * std::min(1.f, 1.5f * duckEnv);
                auto softCeil = [](float v) {
                    float a = std::fabs(v);
                    return a <= 0.8f ? v : std::copysign(0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f), v);
                };
                float vL = softCeil((wL - hpL) * duck), vR = softCeil((wR - hpR) * duck);
                wL += (vL - wL) * drumSm; wR += (vR - wR) * drumSm;
            }
        }
        fbL = wL; fbR = wR;
        float oL = inL * drySm + lL + wL, oR = inR * drySm + lR + wR;
        if (!pre && wetRec) {
            loopOut(oL, oR);
            oL += lL; oR += lR;
        }
        trackTake();
        trackEcho(wL, wR, beat, dt);
        {
            const int w = scopeW;
            scope[0][w] = 0.5f * (lL + lR);
            scope[1][w] = 0.5f * (wL + wR);
            scopeW = (w + 1) & (kEchoScope - 1);
        }
        smooth(masterSm, params[MASTER_PARAM].getValue(), 0.01f);
        auto outCeil = [](float v) {
            float a = std::fabs(v);
            return a <= 8.f ? v : std::copysign(8.f + 2.f * std::tanh((a - 8.f) / 2.f), v);
        };
        outputs[OUT_L_OUTPUT].setVoltage(outCeil(5.f * oL * masterSm) * songG);
        outputs[OUT_R_OUTPUT].setVoltage(outCeil(5.f * oR * masterSm) * songG);
        songMeter(outputs[OUT_L_OUTPUT].getVoltage(), outputs[OUT_R_OUTPUT].getVoltage());

        blink += dt;
        if (blink >= 0.25f) blink -= 0.25f;
        echoloop::flashes(looper, blink, recFlash, playFlash, onceFlash);
    }

    void trackTake() {
        const int st = looper.st;
        if (st == EchoLooper::REC && prevSt != EchoLooper::REC) {
            uStereo = stereo; stereo = inputs[IN_R_INPUT].isConnected();
            replacing = false;
        }
        if (looper.swaps != swapsSeen) { swapsSeen = looper.swaps; std::swap(stereo, uStereo); takeGen++; }
        if (prevSt == EchoLooper::REC && st != EchoLooper::REC) { takeClosed = true; takeGen++; chopAnchor(); }
        if (st == EchoLooper::EMPTY && prevSt != EchoLooper::EMPTY) { takeClosed = true; takeGen++; gateOff = accent = 0; stereo = false; }
        prevSt = st;
        if (takeClosed && st != EchoLooper::REC && looper.arm != EchoLooper::A_REC) {
            params[STRIP_PARAM].setValue(1.f);
            takeClosed = false;
        }
    }
    void trackEcho(float wL, float wR, float beat, float dt) {
        const int L = playLen();
        if (looper.playing() && L > 0) echoPos = (float)looper.pos / L;
        else {
            rollPhase += dt / (beat > 0.f ? 4.f * beat : 4.f);
            if (rollPhase >= 1.f) rollPhase -= std::floor(rollPhase);
            echoPos = rollPhase;
        }
        const int c = clamp((int)(echoPos * kEchoCols), 0, kEchoCols - 1);
        const float v = std::max(std::fabs(wL), std::fabs(wR));
        if (c != echoCol) { echoCol = c; echoPk[c] = v; }
        else echoPk[c] = std::max(echoPk[c], v);
    }

    json_t* dataToJson() override {
        json_t* root = json_object();
        json_t* arr = json_array();
        for (int s = 0; s < kSlots; s++) {
            if (!slotUsed[s]) { json_array_append_new(arr, json_null()); continue; }
            json_t* v = json_array();
            for (int i = 0; i < kPresetN; i++) json_array_append_new(v, json_real(slots[s][i]));
            json_array_append_new(arr, v);
        }
        json_object_set_new(root, "presets", arr);
        json_t* mine = json_array();
        for (int s = 0; s < kSlots; s++) json_array_append_new(mine, json_boolean(slotMine[s]));
        json_object_set_new(root, "stored", mine);
        json_object_set_new(root, "curSlot", json_integer(curSlot));
        json_object_set_new(root, "curBank", json_integer(curBank));
        json_object_set_new(root, "clockDiv", json_integer(clockDiv));
        json_object_set_new(root, "trails", json_boolean(trails));
        json_object_set_new(root, "tempoKnob", json_true());
        json_object_set_new(root, "echoLoop", json_true());
        json_object_set_new(root, "freeTime", json_boolean(freeTime));
        json_t* sf = json_array();
        for (int s = 0; s < kSlots; s++) json_array_append_new(sf, json_boolean(slotFree[s]));
        json_object_set_new(root, "slotFree", sf);
        json_object_set_new(root, "playing", json_integer(looper.st == EchoLooper::PLAY ? 1 : 0));
        json_object_set_new(root, "gateOff", json_integer(gateOff));
        json_object_set_new(root, "accent", json_integer(accent));
        json_object_set_new(root, "view", json_integer(view));
        json_object_set_new(root, "stereo", json_boolean(stereo));
        return root;
    }
    void dataFromJson(json_t* root) override {
        if (json_t* arr = json_object_get(root, "presets")) {
            for (int s = 0; s < kSlots && s < (int)json_array_size(arr); s++) {
                json_t* v = json_array_get(arr, s);
                slotUsed[s] = json_is_array(v) && json_array_size(v) == (size_t)kPresetN;
                if (slotUsed[s])
                    for (int i = 0; i < kPresetN; i++) slots[s][i] = (float)json_number_value(json_array_get(v, i));
            }
        }
        if (json_t* mine = json_object_get(root, "stored"))
            for (int s = 0; s < kSlots && s < (int)json_array_size(mine); s++)
                slotMine[s] = slotUsed[s] && json_is_true(json_array_get(mine, s));
        if (json_t* j = json_object_get(root, "curSlot")) curSlot = clamp((int)json_integer_value(j), -1, kSlots - 1);
        if (json_t* j = json_object_get(root, "curBank")) curBank = clamp((int)json_integer_value(j), 0, kBanks - 1);
        if (json_t* j = json_object_get(root, "clockDiv")) clockDiv = clamp((int)json_integer_value(j), 0, 2);
        if (json_t* j = json_object_get(root, "trails")) trails = json_boolean_value(j);
        if (!json_object_get(root, "tempoKnob")) params[TEMPO_PARAM].setValue(kTempoFree);
        if (!json_object_get(root, "echoLoop")) params[ECHOLOOP_PARAM].setValue(params[PREFX_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        freeTime = json_is_true(json_object_get(root, "freeTime"));
        timeSeen = subSeen = -1.f;
        json_t* sf = json_object_get(root, "slotFree");
        for (int s = 0; s < kSlots; s++) slotFree[s] = json_is_true(json_array_get(sf, s));
        gateOff = (int)json_integer_value(json_object_get(root, "gateOff")) & 0xff;
        accent = (int)json_integer_value(json_object_get(root, "accent")) & 0xff;
        view = clamp((int)json_integer_value(json_object_get(root, "view")), 0, 2);
        if (json_t* j = json_object_get(root, "stereo")) stereo = json_boolean_value(j);
        if (json_t* j = json_object_get(root, "playing")) { loadPlay = json_integer_value(j) > 0 ? 1 : 0; applyLoadPlay(); }
    }
};

typedef SynTHBloKEcho EC;

namespace {
std::string EchoLenQuantity::getDisplayValueString() {
    int v = (int)getValue();
    return v <= 0 ? "Free (record until REC / PLAY)" : string::f("Record %d beat%s", v, v == 1 ? "" : "s");
}
}

namespace {

#include "PolishTheme.hpp"
#include "NztLook.hpp"
#include "NztWordKey.hpp"
static void ecFlat(NVGcontext* vg, Vec s, NVGcolor fill, NVGcolor ink, const char* label, float size, bool jackOn = false) {
    NztAccentOff none;
    nvgBeginPath(vg);
    nvgRect(vg, 0.f, 0.f, s.x, s.y);
    nvgFillColor(vg, fill);
    nvgFill(vg);
    if (jackOn) nztsoft::dot(vg, s.x - 2.4f, 2.4f, ink);
    nztsoft::text(vg, s.x * 0.5f, s.y * 0.5f, size, ink, label);
}
struct EcCell : oled::Cell {
    void drawLayer(const DrawArgs& args, int layer) override {
        app::ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        const bool on = lit(), jackOn = module && jack >= 0 && module->inputs[jack].isConnected();
        const int kind = keyTint ? 0 : nztTransportKind(label);
        if (keyTint || kind) {
            const NVGcolor col = keyTint ? keyCol : kind == 1 ? nvgRGB(0x40, 0xd9, 0x66) : nvgRGB(0xff, 0x33, 0x26);
            ecFlat(args.vg, box.size, on ? nztsoft::hot(col) : nztsoft::soft(col, keyTint ? 0.28f : 0.3f), on ? nztsoft::inkOn(col) : nztsoft::hot(col, 0.2f), label, fontSize, jackOn);
        }
        else ecFlat(args.vg, box.size, on ? oled::litFill() : oled::offFill(), on ? oled::ink() : kNztSnow, label, fontSize, jackOn);
    }
};
struct PtTintCell : oled::Cell {
    NVGcolor tint = oled::acc();
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        bool on = lit();
        if (nztTransportKey(args, box.size, label, on, fontSize, module && jack >= 0 && module->inputs[jack].isConnected())) return;
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        nvgFillColor(args.vg, on ? oled::acc() : oled::offFill());
        nvgFill(args.vg);
        if (module && jack >= 0 && module->inputs[jack].isConnected()) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, W - 2.4f, 2.4f, 1.1f);
            nvgFillColor(args.vg, on ? oled::ink() : oled::amber());
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, fontSize);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, on ? oled::ink() : oled::amber());
        nvgText(args.vg, W * 0.5f, H * 0.5f, label, NULL);
    }
};
struct PtCountCell : EcCell {
    char text[12] = "COUNT OFF";
    PtCountCell() { label = text; latch = true; }
    void set(int v) { if (ParamQuantity* pq = getParamQuantity()) pq->setValue((float)((v % 5 + 5) % 5)); }
    int get() { ParamQuantity* pq = getParamQuantity(); return pq ? (int)std::round(pq->getValue()) : 0; }
    void step() override {
        int v = get();
        if (v > 0) snprintf(text, sizeof text, "COUNT %d", v);
        else snprintf(text, sizeof text, "COUNT OFF");
        oled::Cell::step();
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) { if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this); set(get() + 1); e.consume(this); return; }
        oled::Cell::onButton(e);
    }
    void onHoverScroll(const HoverScrollEvent& e) override {
        if (e.scrollDelta.y == 0.f) return;
        set(clamp(get() + (e.scrollDelta.y > 0.f ? 1 : -1), 0, 4));
        e.consume(this);
    }
};

struct EchoRing : TransparentWidget {
    Module* module = NULL;
    int param = 0;
    float width = 1.8f;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float v = module ? module->paramQuantities[param]->getScaledValue() : 0.5f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - width * 0.8f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, rr, a0, a1, NVG_CW);
        nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, 40));
        nvgStrokeWidth(args.vg, width);
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(args.vg, oled::tRGBA(255, 112, 15, 235));
            nvgStrokeWidth(args.vg, width);
            nvgStroke(args.vg);
        }
    }
};

struct EchoLabel : TransparentWidget {
    std::string text;
    bool face = false;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 7.f);
        nvgTextLetterSpacing(args.vg, 0.6f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, face && nztLightNow() ? nvgRGB(0x4a, 0x47, 0x43) : oled::tRGB(0xbb, 0xbb, 0xbb));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, text.c_str(), NULL);
    }
};

typedef PtTintCell EchoTintCell;

typedef PtCountCell EchoCountCell;

inline float u(float v) { return v * 0.5f; }
inline Vec uv(float x, float y) { return Vec(x * 0.5f, y * 0.5f); }
inline NVGcolor laneCol(int k, int a = 255) { return nvgTransRGBA(k == 0 ? nztRampCol(0.f) : nvgRGB(0xff, 0x7a, 0x00), (unsigned char)a); }

const float kSX = 22.f, kSY = 56.f, kSW = 886.f, kSH = 478.f;
const float kWaveX0 = 74.f - kSX, kWaveX1 = 898.f - kSX;
const float kLaneY[2][2] = {{130.f - kSY, 206.f - kSY}, {207.f - kSY, 259.f - kSY}};

struct EchoScreen : TransparentWidget {
    EC* module = NULL;
    enum { kBands = 48 };
    dsp::RealFFT fft{kEchoScope};
    float win[kEchoScope];
    float band[2][kBands] = {}, hold[2][kBands] = {};
    float wave[kEchoCols] = {};
    int waveKey[3] = {-1, -1, -1};
    int zoom = 1;

    EchoScreen() {
        for (int i = 0; i < kEchoScope; i++) win[i] = 0.5f - 0.5f * std::cos(2.f * (float)M_PI * i / kEchoScope);
    }
    float text(NVGcontext* vg, float x, float y, float size, NVGcolor col, const char* t, int align = NVG_ALIGN_LEFT) {
        nvgFontSize(vg, size);
        nvgTextAlign(vg, align | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, col.r == col.g && col.g == col.b && col.r > 0.55f ? kNztSnow : col);
        nvgText(vg, x, y, t, NULL);
        float b[4];
        return nvgTextBounds(vg, 0.f, 0.f, t, NULL, b);
    }
    float pair(NVGcontext* vg, float x, float y, const char* name, const char* val, bool hot = false) {
        const float w = text(vg, x, y + 0.3f, 5.6f, oled::dim(), name);
        return x + w + 3.5f + text(vg, x + w + 3.5f, y, 7.f, hot ? oled::litFill() : oled::amber(), val);
    }

    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        const float W = box.size.x, H = box.size.y;
        nztGlass(args.vg, W, H);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgScissor(args.vg, 0, 0, W, H);
        drawLoopLine(args.vg);
        drawEchoLine(args.vg);
        const int v = module ? module->view : 0;
        for (int k = 0; k < 2; k++) {
            const float y0 = u(kLaneY[k][0]), y1 = u(kLaneY[k][1]);
            text(args.vg, u(32.f - kSX), 0.5f * (y0 + y1), 5.6f, laneCol(k), k == 0 ? "LOOP" : "ECHO");
            if (v == 1) drawSpectrum(args.vg, k, y0, y1);
            else if (v == 2) drawScope(args.vg, k, y0, y1);
            else if (k == 0) drawLoopWave(args.vg, y0, y1);
            else drawEchoWave(args.vg, y0, y1);
        }
        nvgResetScissor(args.vg);
    }

    void drawLoopLine(NVGcontext* vg) {
        const float y = u(80.f - kSY);
        const EchoLooper* lp = module ? &module->looper : NULL;
        float x = u(32.f - kSX);
        x += text(vg, x, y, 10.f, laneCol(0), "LOOP") + 5.f;
        const char* st = "FULL";
        NVGcolor sc = oled::acc();
        char cnt[24];
        if (lp) {
            static const char* const kState[6] = {"EMPTY", "REC", "PLAY", "REC", "STOP", "ONCE"};
            st = kState[clamp((int)lp->st, 0, 5)];
            if (lp->st == EchoLooper::EMPTY || lp->st == EchoLooper::STOP) sc = oled::dim();
            if (lp->st == EchoLooper::REC) sc = nvgRGB(0xff, 0x4a, 0x3c);
            if (lp->counting()) { snprintf(cnt, sizeof cnt, "COUNT %d", lp->counting()); st = cnt; sc = oled::litFill(); }
            else if (lp->arm != EchoLooper::A_NONE && module->blink < 0.125f) { st = echoloop::kArmName[clamp(lp->arm, 0, 7)]; sc = oled::litFill(); }
        }
        text(vg, x, y, 7.f, sc, st);
        char len[16] = "1 BAR", c[8] = "OFF", lvl[16] = "-12 dB", bpm[20] = "120 BPM", tm[16] = "";
        bool st2 = true;
        if (module) {
            const int v = (int)std::round(module->params[EC::LEN_PARAM].getValue());
            if (v <= 0) snprintf(len, sizeof len, "FREE");
            else if (v % 4 == 0) snprintf(len, sizeof len, "%d BAR", v / 4);
            else snprintf(len, sizeof len, "%d BT", v);
            const int ci = (int)std::round(module->params[EC::COUNTIN_PARAM].getValue());
            if (ci > 0) snprintf(c, sizeof c, "%d", ci);
            if (!module->inputs[EC::IN_L_INPUT].isConnected() && !module->inputs[EC::IN_R_INPUT].isConnected()) snprintf(lvl, sizeof lvl, "--");
            else if (module->inPk < 0.004f) snprintf(lvl, sizeof lvl, "-48 dB");
            else snprintf(lvl, sizeof lvl, "%.0f dB", 20.f * std::log10(module->inPk));
            if (module->source > 0 && module->beatNow > 0.f) snprintf(bpm, sizeof bpm, "%.0f BPM", 60.f / module->beatNow);
            else snprintf(bpm, sizeof bpm, "FREE");
            st2 = lp->len > 0 || lp->st == EchoLooper::REC ? module->stereo : module->inputs[EC::IN_R_INPUT].isConnected();
            const int n = lp->st == EchoLooper::REC ? lp->pos : module->playLen();
            if (n > 0) snprintf(tm, sizeof tm, "%.2f s", n / lp->sr);
        } else snprintf(tm, sizeof tm, "2.00 s");
        text(vg, u(176.f - kSX), y + 0.3f, 5.6f, oled::dim(), st2 ? "STEREO" : "MONO");
        pair(vg, u(238.f - kSX), y, "LEN", len);
        pair(vg, u(336.f - kSX), y, "COUNT", c);
        pair(vg, u(430.f - kSX), y, "IN", lvl);
        pair(vg, u(514.f - kSX), y, "TEMPO", bpm);
        const int cur = module ? (module->barPos + 3) % 4 : 0;
        const bool tempo = !module || module->source > 0;
        for (int k = 0; k < 4; k++) {
            nvgBeginPath(vg);
            nvgRect(vg, u(632.f - kSX) + k * 5.f, y - 1.6f, 3.4f, 3.4f);
            nvgFillColor(vg, tempo && k == cur ? oled::litFill() : nvgRGB(0x3a, 0x3a, 0x3d));
            nvgFill(vg);
        }
        text(vg, u(700.f - kSX), y, 7.f, oled::amber(), tm);
    }
    void drawEchoLine(NVGcontext* vg) {
        const float y = u(391.f - kSY);
        float x = u(32.f - kSX);
        x += text(vg, x, y, 10.f, laneCol(1), "ECHO") + 5.f;
        const char* type = "TAPE";
        char t[16] = "375 ms", rep[16] = "48%";
        const char* sub = "1/8.";
        bool free = false;
        if (module) {
            type = kEchoTypeName[clamp((int)module->params[EC::TYPE_PARAM].getValue(), 0, ET_NUM - 1)];
            if (module->timeNow < 1.f) snprintf(t, sizeof t, "%.0f ms", module->timeNow * 1000.f);
            else snprintf(t, sizeof t, "%.2f s", module->timeNow);
            sub = kEchoSub[clamp((int)module->params[EC::SUBDIV_PARAM].getValue(), 0, 10)].name;
            snprintf(rep, sizeof rep, "%.0f%%", module->params[EC::FEEDBACK_PARAM].getValue() * 100.f);
            free = module->freeTime && module->curType != ET_SLAP && module->source > 0;
            if (free) sub = "FREE";
            if (module->freezeNow) type = "FREEZE";
            else if (!module->onNow) type = "OFF";
        }
        text(vg, x, y, 7.f, module && !module->onNow ? oled::dim() : oled::amber(), type);
        pair(vg, u(172.f - kSX), y, "TIME", t, free);
        pair(vg, u(262.f - kSX), y, "SUBDIV", sub);
        pair(vg, u(370.f - kSX), y, "REPEATS", rep);
        if (module && module->bank() > 0 && module->curBank == module->bank() && module->curSlot >= 0 && module->curSlot < kGenreN)
            text(vg, u(487.f - kSX), y, 5.2f, laneCol(0), kGenre[module->curBank - 1][module->curSlot].cell, NVG_ALIGN_RIGHT);
    }

    void fillWave(NVGcontext* vg, const float* pk, int n, const char* in, float y0, float y1, int k) {
        const float x0 = u(kWaveX0), x1 = u(kWaveX1), yc = 0.5f * (y0 + y1), hh = 0.5f * (y1 - y0) - 2.f, cw = (x1 - x0) / n;
        std::vector<float> h(n);
        for (int c = 0; c < n; c++)
            h[c] = std::max(0.4f, std::min(1.f, 0.8f * pk[c] + 0.1f * (pk[std::max(0, c - 1)] + pk[std::min(n - 1, c + 1)])) * hh);
        nvgBeginPath(vg);
        nvgMoveTo(vg, x0, yc - h[0]);
        for (int c = 0; c < n; c++) nvgLineTo(vg, x0 + (c + 0.5f) * cw, yc - h[c]);
        nvgLineTo(vg, x1, yc - h[n - 1]);
        nvgLineTo(vg, x1, yc + h[n - 1]);
        for (int c = n - 1; c >= 0; c--) nvgLineTo(vg, x0 + (c + 0.5f) * cw, yc + h[c]);
        nvgLineTo(vg, x0, yc + h[0]);
        nvgClosePath(vg);
        nvgFillColor(vg, laneCol(k, 40));
        nvgFill(vg);
        for (int a = 0; a < n;) {
            if (in && !in[a]) { a++; continue; }
            int b = a;
            while (b < n && (!in || in[b])) b++;
            nvgSave(vg);
            nvgIntersectScissor(vg, x0 + a * cw, y0, (b - a) * cw, y1 - y0);
            nvgFillColor(vg, laneCol(k, 150));
            nvgFill(vg);
            nvgStrokeColor(vg, laneCol(k, 235));
            nvgStrokeWidth(vg, 0.7f);
            nvgStroke(vg);
            nvgRestore(vg);
            a = b;
        }
    }
    void flat(NVGcontext* vg, float y) {
        nvgBeginPath(vg);
        for (float x = u(kWaveX0); x < u(kWaveX1); x += 4.f) { nvgMoveTo(vg, x, y); nvgLineTo(vg, std::min(x + 2.f, u(kWaveX1)), y); }
        nvgStrokeColor(vg, oled::grey(0xb4, 70));
        nvgStrokeWidth(vg, 0.6f);
        nvgStroke(vg);
    }
    void head(NVGcontext* vg, float f, float y0, float y1, NVGcolor col) {
        const float x = u(kWaveX0) + (u(kWaveX1) - u(kWaveX0)) * clamp(f, 0.f, 1.f);
        nvgBeginPath(vg);
        nvgMoveTo(vg, x, y0 + 0.5f);
        nvgLineTo(vg, x, y1 - 0.5f);
        nvgStrokeColor(vg, col);
        nvgStrokeWidth(vg, 1.2f);
        nvgStroke(vg);
    }
    void ticks(NVGcontext* vg, int beats, double beatLen, double start, double span, int len, float y0) {
        if (beats < 2 || beatLen <= 0.0 || span / beatLen > 64.0) return;
        nvgBeginPath(vg);
        for (int k = 0; k < beats; k++) {
            double d = std::fmod(k * beatLen - start, (double)len);
            if (d < 0.0) d += len;
            if (d > span || (k == 0 && zoom == 1)) continue;
            const float x = u(kWaveX0) + (u(kWaveX1) - u(kWaveX0)) * (float)(d / span);
            nvgMoveTo(vg, x, y0 + 0.5f);
            nvgLineTo(vg, x, y0 + (k % 4 == 0 ? 5.f : 3.f));
        }
        nvgStrokeColor(vg, oled::grey(0xb4, 150));
        nvgStrokeWidth(vg, 0.7f);
        nvgStroke(vg);
    }
    void readWave(const EchoLooper& lp, double start, double span, int maxTaps, float* out) {
        const int len = lp.len, cap = std::min((int)lp.l.size(), (int)lp.r.size());
        const double per = span / kEchoCols;
        const int taps = std::max(1, std::min(maxTaps, (int)per));
        for (int c = 0; c < kEchoCols; c++) {
            out[c] = 0.f;
            for (int k = 0; k < taps; k++) {
                double at = std::fmod(start + (c + (double)k / taps) * per, (double)std::max(1, len));
                if (at < 0.0) at += len;
                const int i = (int)at;
                if (i >= 0 && i < cap) out[c] = std::max(out[c], std::max(std::fabs(lp.l[i]), std::fabs(lp.r[i])));
            }
        }
    }
    void drawLoopWave(NVGcontext* vg, float y0, float y1) {
        const float yc = 0.5f * (y0 + y1);
        if (!module) {
            float pk[kEchoCols];
            for (int c = 0; c < kEchoCols; c++) {
                const int b = c * 8 / kEchoCols;
                static const float a[8] = {0.95f, 0.4f, 0.62f, 0.4f, 0.85f, 0.35f, 0.7f, 0.5f};
                pk[c] = 0.05f + a[b] * std::exp(-2.6f * (c * 8.f / kEchoCols - b));
            }
            fillWave(vg, pk, kEchoCols, NULL, y0, y1, 0);
            ticks(vg, 8, 1.0, 0.0, 8.0, 8, y0);
            head(vg, 0.4f, y0, y1, oled::acc());
            return;
        }
        const EchoLooper& lp = module->looper;
        if (lp.st == EchoLooper::REC) {
            const int n = lp.pos, want = lp.recTarget > 0 ? lp.recTarget : lp.recBeats > 0 && lp.tempoBeat > 0.f ? (int)(lp.recBeats * lp.tempoBeat) : 0;
            const int total = std::max(1, std::max(n, want > 0 ? want : (int)(2.f * lp.sr)));
            float pk[kEchoCols];
            char in[kEchoCols];
            const int cap = std::min((int)lp.l.size(), (int)lp.r.size());
            for (int c = 0; c < kEchoCols; c++) {
                const double a = (double)c * total / kEchoCols, per = (double)total / kEchoCols;
                pk[c] = 0.f;
                in[c] = a < n;
                for (int k = 0; k < 48 && in[c]; k++) {
                    const int i = (int)(a + per * k / 48);
                    if (i < n && i < cap) pk[c] = std::max(pk[c], std::max(std::fabs(lp.l[i]), std::fabs(lp.r[i])));
                }
            }
            fillWave(vg, pk, kEchoCols, in, y0, y1, 0);
            head(vg, (float)n / total, y0, y1, nvgRGB(0xff, 0x33, 0x26));
            return;
        }
        const int len = lp.len;
        if (len <= 0) { zoom = 1; waveKey[0] = -1; flat(vg, yc); return; }
        if (zoom > 1) {
            const double span = (double)len / zoom, start = lp.pos - 0.5 * span;
            float pk[kEchoCols];
            readWave(lp, start, span, 48, pk);
            fillWave(vg, pk, kEchoCols, NULL, y0, y1, 0);
            ticks(vg, lp.beats, lp.beatLen, start, span, len, y0);
            head(vg, 0.5f, y0, y1, lp.playing() ? oled::acc() : oled::dim());
            char z[8];
            snprintf(z, sizeof z, "x%d", zoom);
            text(vg, u(kWaveX1), y0 + 5.f, 6.f, oled::amber(), z, NVG_ALIGN_RIGHT);
            return;
        }
        const int key[3] = {module->takeGen, len, lp.swaps};
        if (!std::equal(key, key + 3, waveKey)) {
            std::copy(key, key + 3, waveKey);
            readWave(lp, 0.0, len, 2048, wave);
        }
        const int L = module->playLen();
        char in[kEchoCols];
        for (int c = 0; c < kEchoCols; c++) {
            const int at = (int)((c + 0.5) * len / kEchoCols);
            const int e = L > 0 ? clamp((int)((int64_t)at * 8 / L), 0, 7) : 0;
            in[c] = at < L && !((module->gateOff >> e) & 1) && (!module->chopped || (at >= module->rollStart && at < module->rollStart + module->rollLen));
        }
        fillWave(vg, wave, kEchoCols, in, y0, y1, 0);
        ticks(vg, lp.beats, lp.beatLen, 0.0, len, len, y0);
        head(vg, (float)lp.pos / len, y0, y1, lp.playing() ? oled::acc() : oled::dim());
    }
    void drawEchoWave(NVGcontext* vg, float y0, float y1) {
        float pk[kEchoCols];
        for (int c = 0; c < kEchoCols; c++) {
            if (module) { pk[c] = module->echoPk[c]; continue; }
            pk[c] = 0.04f;
            for (int b = 0; b < 8; b++)
                for (int r = 1; r < 4; r++) {
                    const float f = std::fmod(c * 8.f / kEchoCols - b - 1.5f * r + 16.f, 8.f);
                    if (f < 2.f) pk[c] = std::max(pk[c], (b % 4 == 0 ? 0.85f : 0.4f) * std::pow(0.6f, (float)r) * std::exp(-2.2f * f));
                }
        }
        fillWave(vg, pk, kEchoCols, NULL, y0, y1, 1);
        head(vg, module ? module->echoPos : 0.4f, y0, y1, oled::acc());
    }
    void measure(int k) {
        alignas(16) float in[kEchoScope], sp[2 * kEchoScope];
        const int w = module->scopeW;
        for (int i = 0; i < kEchoScope; i++) in[i] = module->scope[k][(w + i) & (kEchoScope - 1)] * win[i];
        fft.rfft(in, sp);
        const float binHz = module->looper.sr / kEchoScope, r = std::pow(16000.f / 30.f, 1.f / kBands);
        auto amp2 = [&](int b) { b = clamp(b, 1, kEchoScope / 2 - 1); return (sp[2 * b] * sp[2 * b] + sp[2 * b + 1] * sp[2 * b + 1]) * 16.f / ((float)kEchoScope * kEchoScope); };
        for (int b = 0; b < kBands; b++) {
            const float fa = 30.f * std::pow(r, (float)b), fb = fa * r, fc = std::sqrt(fa * fb);
            const int ka = (int)std::ceil(fa / binHz), kb = (int)std::floor(fb / binHz);
            float p = 0.f;
            if (kb < ka) p = amp2((int)std::round(fc / binHz));
            else for (int i = ka; i <= kb; i++) p += amp2(i);
            const float v = clamp((10.f * std::log10(p + 1e-12f) + 3.f * std::log2(fc / 1000.f) + 72.f) / 66.f, 0.f, 1.f);
            float& q = band[k][b];
            q = v > q ? q + (v - q) * 0.6f : std::max(v, q - 0.03f);
            hold[k][b] = std::max(q, hold[k][b] - 0.006f);
        }
    }
    void drawSpectrum(NVGcontext* vg, int k, float y0, float y1) {
        if (module) measure(k);
        const float x0 = u(kWaveX0), x1 = u(kWaveX1), yb = y1 - 1.f, h = y1 - y0 - 3.f;
        for (int pass = 0; pass < 2; pass++) {
            const float* v = pass == 0 ? band[k] : hold[k];
            nvgBeginPath(vg);
            if (pass == 0) nvgMoveTo(vg, x0, yb);
            for (int b = 0; b < kBands; b++) {
                const float x = x0 + (x1 - x0) * b / (kBands - 1), y = yb - v[b] * h;
                if (pass == 1 && b == 0) nvgMoveTo(vg, x, y); else nvgLineTo(vg, x, y);
            }
            if (pass == 0) {
                nvgLineTo(vg, x1, yb);
                nvgClosePath(vg);
                nvgFillColor(vg, laneCol(k, 130));
                nvgFill(vg);
            } else {
                nvgStrokeColor(vg, oled::grey(0xff, 110));
                nvgStrokeWidth(vg, 0.5f);
                nvgStroke(vg);
            }
        }
    }
    void drawScope(NVGcontext* vg, int k, float y0, float y1) {
        const float x0 = u(kWaveX0), x1 = u(kWaveX1), yc = 0.5f * (y0 + y1), hh = 0.5f * (y1 - y0) - 2.f;
        if (!module) { flat(vg, yc); return; }
        const int N = kEchoScope, show = N / 2, pts = 400, w = module->scopeW;
        const float* sc = module->scope[k];
        auto at = [&](int i) { return sc[(w + i) & (N - 1)]; };
        int start = N - show;
        for (int i = N - show; i > 0; i--) if (at(i - 1) <= 0.f && at(i) > 0.f) { start = i; break; }
        nvgBeginPath(vg);
        for (int i = 0; i < pts; i++) {
            const float x = x0 + (x1 - x0) * i / (pts - 1), y = yc - clamp(at(start + i * show / pts), -1.f, 1.f) * hh;
            if (i == 0) nvgMoveTo(vg, x, y); else nvgLineTo(vg, x, y);
        }
        nvgStrokeColor(vg, laneCol(k, 240));
        nvgStrokeWidth(vg, 0.8f);
        nvgStroke(vg);
    }

    bool overLoop(Vec p) { return p.y >= u(kLaneY[0][0]) && p.y < u(kLaneY[0][1]); }
    void onHoverScroll(const HoverScrollEvent& e) override {
        if (!module || module->view != 0 || e.scrollDelta.y == 0.f || !overLoop(e.pos)) return;
        zoom = clamp(e.scrollDelta.y > 0.f ? zoom * 2 : zoom / 2, 1, 32);
        e.consume(this);
    }
    void onButton(const ButtonEvent& e) override {
        if (!module || e.action != GLFW_PRESS || !overLoop(e.pos)) return;
        if (e.button == GLFW_MOUSE_BUTTON_RIGHT && zoom > 1) { zoom = 1; e.consume(this); }
    }
};

struct EchoViewKey : OpaqueWidget {
    EC* module = NULL;
    bool hover = false;
    double pressT = -1.0;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        static const char* const kName[3] = {"WAVE", "SPEC", "SCOPE"};
        const bool on = system::getTime() - pressT < 0.15;
        ecFlat(args.vg, box.size, on ? oled::litFill() : oled::offFill(), on ? oled::ink() : kNztSnow, module && hover ? kName[clamp(module->view, 0, 2)] : "VIEW", 6.f);
    }
    void onEnter(const EnterEvent& e) override { hover = true; }
    void onLeave(const LeaveEvent& e) override { hover = false; }
    void onButton(const ButtonEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
        if (module) module->view = (module->view + 1) % 3;
        pressT = system::getTime();
        e.consume(this);
    }
};

struct EchoPad : app::ParamWidget {
    EC* mod = NULL;
    int c = 0;
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        NztAccentOff off;
        const NVGcolor col = nztRampCol(0.f);
        bool has = !mod, head = !mod && c == 3, rec = false, gated = false, acc = false;
        if (mod) {
            const EchoLooper& lp = mod->looper;
            if (lp.st == EchoLooper::REC) {
                const int total = lp.recTarget > 0 ? lp.recTarget : (int)(lp.recBeats * lp.tempoBeat);
                rec = total > 0 ? c <= (int)((int64_t)lp.pos * 8 / total) : mod->blink < 0.125f;
            } else if (lp.len > 0) {
                has = true;
                const int L = mod->playLen();
                if (mod->pend == c) head = mod->blink < 0.125f;
                else if (mod->pend < 0) head = lp.playing() && L > 0 && c == clamp((int)((int64_t)lp.pos * 8 / L), 0, 7);
            }
            gated = (mod->gateOff >> c) & 1;
            acc = !gated && (mod->accent >> c) & 1;
        }
        NVGcolor fill = nvgLerpRGBA(oled::idle(), col, 0.1f);
        if (rec) fill = nvgRGB(0xff, 0x33, 0x26);
        else if (has && gated) fill = head ? nvgRGB(0x50, 0x50, 0x50) : oled::idle();
        else if (head) fill = nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.45f);
        else if (has) fill = nvgLerpRGBA(oled::idle(), col, 0.36f);
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 0.f, 0.f, box.size.x, box.size.y);
        nvgFillColor(args.vg, fill);
        nvgFill(args.vg);
        if (has && acc && !rec) {
            const float w = box.size.x * 0.4f, h = box.size.y * 0.4f;
            nvgBeginPath(args.vg);
            nvgRect(args.vg, 0.5f * (box.size.x - w), 0.5f * (box.size.y - h), w, h);
            nvgFillColor(args.vg, nvgRGB(0xff, 0xf4, 0xd0));
            nvgFill(args.vg);
        }
    }
    void onButton(const ButtonEvent& e) override {
        const bool gate = mod && mod->gateMode();
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_RIGHT && gate) { mod->gatePad(c, true); e.consume(this); return; }
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
            if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); }
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct EchoChop : app::ParamWidget {
    int get() { ParamQuantity* pq = getParamQuantity(); return pq ? clamp((int)std::round(pq->getValue()), 1, 8) : 8; }
    void set(int v) { if (ParamQuantity* pq = getParamQuantity()) pq->setValue((float)clamp(v, 1, 8)); }
    float segW() { return (box.size.x - 4.f) / 8.f; }
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        const int n = get();
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) {
            char t[12];
            if (n >= 8) snprintf(t, sizeof t, "CHOP");
            else snprintf(t, sizeof t, "CHOP %d/8", n);
            nvgFontFaceId(args.vg, font->handle);
            nvgFontSize(args.vg, 5.5f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, n < 8 ? oled::litFill() : kNztSnow);
            nvgText(args.vg, box.size.x * 0.5f, 4.6f, t, NULL);
        }
        for (int i = 0; i < 8; i++) {
            nvgBeginPath(args.vg);
            nvgRect(args.vg, 2.f + i * segW() + 0.4f, 9.f, segW() - 0.8f, box.size.y - 11.5f);
            nvgFillColor(args.vg, i == n - 1 ? oled::litFill() : i < n ? oled::acc(95) : oled::acc(30));
            nvgFill(args.vg);
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
            set((int)((e.pos.x - 2.f) / segW()) + 1);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onHoverScroll(const HoverScrollEvent& e) override {
        if (e.scrollDelta.y == 0.f) return;
        set(get() + (e.scrollDelta.y > 0.f ? 1 : -1));
        e.consume(this);
    }
};

struct SynTHBloKEchoWidget : ModuleWidget {
    oled::Cell* undoCell = NULL;
    oled::Cell* slotCell[kEchoPanelSlots] = {};

    SynTHBloKEchoWidget(EC* module) {
        setModule(module);
        addLightSwap(this, "res/SynTHBloKEcho.svg");
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKEcho.svg")));
        addChild(songlink::RowBadge::create(box.size, module));
        using namespace rack::componentlibrary;
        addStdScrews(this);
        addNztFooter(this);
        addChild(PTTitle::create("ECHO LOOP", "DELAY LOOPER"));

        EchoScreen* scr = createWidget<EchoScreen>(uv(kSX, kSY));
        scr->box.size = uv(kSW, kSH); scr->module = module;
        fsAddScreen(this, scr);

        auto place = [&](oled::Cell* c, float w, float h, const char* lab, float fs) {
            c->box.size = uv(w, h); c->module = module; c->label = lab; c->fontSize = fs;
            addParam(c);
            return c;
        };
        auto cell = [&](float x, float y, float w, float h, int param, const char* lab, float fs) {
            return place(createParam<EcCell>(uv(x, y), module, param), w, h, lab, fs);
        };

        oled::Cell* mon = cell(814.f, 68.f, 40.f, 20.f, EC::STRIP_PARAM, "MON", 6.f);
        mon->setTo = 0;
        oled::Cell* lvl = cell(858.f, 68.f, 40.f, 20.f, EC::STRIP_PARAM, "LVL", 6.f);
        lvl->setTo = 1;
        if (!module) { mon->setTo = 1; lvl->setTo = 0; }

        EchoViewKey* vk = createWidget<EchoViewKey>(uv(30.f, 101.f));
        vk->box.size = uv(50.f, 21.f); vk->module = module;
        addChild(vk);
        EchoCountCell* cc = createParam<EchoCountCell>(uv(84.f, 101.f), module, EC::COUNTIN_PARAM);
        cc->box.size = uv(70.f, 21.f); cc->module = module; cc->fontSize = 5.8f;
        addParam(cc);
        const float lw = (738.f - 6.f * 5.f) / 7.f;
        for (int i = 0; i < kEchoLenN; i++) {
            oled::Cell* c = cell(160.f + i * (lw + 5.f), 101.f, lw, 21.f, EC::LEN_PARAM, kEchoLenName[i], 6.f);
            c->setTo = module ? kEchoLenBeats[i] : i == 3 ? 0 : 1;
            c->keyTint = true; c->keyCol = nztRampCol(i / float(kEchoLenN - 1));
        }

        for (int i = 0; i < 2; i++) {
            oled::Cell* c = cell(30.f, i == 0 ? 270.f : 295.f, 50.f, 21.f, EC::PAD_MODE_PARAM, i == 0 ? "JUMP" : "GATE", 6.f);
            c->setTo = i;
        }
        const float pw = (728.f - 7.f * 6.f) / 8.f;
        for (int i = 0; i < 8; i++) {
            EchoPad* p = createParam<EchoPad>(uv(86.f + i * (pw + 6.f), 270.f), module, EC::PAD_PARAM + i);
            p->box.size = uv(pw, 46.f); p->mod = module; p->c = i;
            addParam(p);
        }
        EchoChop* ch = createParam<EchoChop>(uv(822.f, 270.f), module, EC::CHOP_PARAM);
        ch->box.size = uv(76.f, 46.f);
        addParam(ch);

        struct TC { const char* label; int param, jack; };
        const TC tc[5] = {{"REC", EC::REC_PARAM, EC::REC_INPUT}, {"PLAY", EC::PLAY_PARAM, EC::PLAY_INPUT},
                          {"CLEAR", EC::CLEAR_PARAM, EC::CLEAR_INPUT}, {"ONCE", EC::ONCE_PARAM, EC::ONCE_INPUT},
                          {"UNDO", EC::UNDO_PARAM, EC::UNDO_INPUT}};
        const float tw = (870.f - 4.f * 6.f) / 5.f;
        for (int i = 0; i < 5; i++) {
            oled::Cell* c = cell(30.f + i * (tw + 6.f), 323.f, tw, 46.f, tc[i].param, tc[i].label, 7.5f);
            c->jack = tc[i].jack;
            if (module) {
                if (i == 0) c->flash = &module->recFlash;
                if (i == 1) c->flash = &module->playFlash;
                if (i == 3) c->flash = &module->onceFlash;
            } else if (i == 1) c->green = true;
            if (i == 4) undoCell = c;
        }

        struct EC5 { const char* label; int param; float x, w; };
        const EC5 ec[5] = {{"ON", EC::ON_PARAM, 494.f, 52.f}, {"FREEZE", EC::FREEZE_PARAM, 551.f, 66.f}, {"WET ONLY", EC::KILLDRY_PARAM, 622.f, 74.f},
                           {"LOOP > ECHO", EC::PREFX_PARAM, 701.f, 96.f}, {"ECHO > LOOP", EC::ECHOLOOP_PARAM, 802.f, 96.f}};
        for (int i = 0; i < 5; i++) {
            oled::Cell* c = cell(ec[i].x, 381.f, ec[i].w, 21.f, ec[i].param, ec[i].label, 6.f);
            c->latch = true;
            if (i == 0) { c->keyTint = true; c->keyCol = nvgRGB(0x40, 0xd9, 0x66); c->green = true; }
            if (i == 4 && !module) c->green = true;
        }

        const float dw = (870.f - 5.f * 6.f) / 6.f;
        for (int k = 0; k < ET_NUM; k++) {
            oled::Cell* c = cell(30.f + (k % 6) * (dw + 6.f), 408.f + (k / 6) * 41.f, dw, 36.f, EC::TYPE_PARAM, kEchoTypeName[k], 7.f);
            c->setTo = module ? k : k == ET_TAPE ? 0 : 1;
            c->keyTint = true; c->keyCol = nztRampCol(k / (float)(ET_NUM - 1));
        }
        static const char* const num[kEchoPanelSlots] = {"U1", "U2", "U3", "U4", "U5", "U6", "U7", "U8"};
        const float sw = (870.f - 8.f * 6.f) / 9.f;
        for (int i = 0; i < kEchoPanelSlots; i++) {
            oled::Cell* c = cell(30.f + i * (sw + 6.f), 492.f, sw, 30.f, EC::slotParam(i), num[i], 7.f);
            c->keyCol = nztRampCol(i / float(kEchoPanelSlots - 1));
            c->keyTint = i < 6;
            if (module) c->flash = &module->slotLit[i];
            slotCell[i] = c;
        }
        cell(30.f + 8.f * (sw + 6.f), 492.f, sw, 30.f, EC::STORE_PARAM, "STORE", 7.f)->latch = true;

        auto label = [&](float x, float y, const char* text) {
            EchoLabel* l = createWidget<EchoLabel>(uv(x - 60.f, y - 12.f));
            l->box.size = uv(120.f, 24.f); l->text = text;
            addChild(l);
        };
        auto mm = [](float x, float y) { return Vec(x * 0.5f * 25.4f / 75.f, y * 0.5f * 25.4f / 75.f); };
        auto knob = [&](float x, float y, int param, float k, bool big) {
            addChild(PTTicks::create(mm(x, y), k));
            EchoRing* r = createWidget<EchoRing>(mm2px(mm(x, y).minus(Vec(5.5f * k, 5.5f * k))));
            r->box.size = mm2px(Vec(11.f * k, 11.f * k)); r->module = module; r->param = param; r->width = big ? 1.8f : 1.6f;
            addChild(r);
            if (big) addParam(createParamCentered<NztGK_S>(uv(x, y), module, param));
            else addParam(createParamCentered<NztGK_T>(uv(x, y), module, param));
        };
        static const int kp[9] = {EC::TEMPO_PARAM, EC::TIME_PARAM, EC::SUBDIV_PARAM, EC::FEEDBACK_PARAM, EC::TONE_PARAM,
                                  EC::MOD_PARAM, EC::SPACE_PARAM, EC::LEVEL_PARAM, EC::LOOP_LEVEL_PARAM};
        static const char* const kn[9] = {"TEMPO", "TIME", "SUBDIV", "REPEATS", "TONE", "MOD", "SPACE", "ECHO", "LOOP"};
        for (int i = 0; i < 9; i++) {
            const float x = 22.f + 886.f / 9.f * (i + 0.5f);
            label(x, 547.5f, kn[i]);
            knob(x, 585.5f, kp[i], 0.8f, false);
        }

        const float yJ = 690.f, yL = 648.f;
        auto in = [&](float x, int id) { addInput(createInputCentered<SmallJack>(uv(x, yJ), module, id)); };
        in(56.f, EC::IN_L_INPUT);
        in(102.f, EC::IN_R_INPUT);
        label(56.f, yL, "L"); label(79.f, yL, "IN"); label(102.f, yL, "R");
        label(167.f, yL, "CLOCK");
        in(167.f, EC::CLOCK_INPUT);
        struct RB { const char* label; int param, jack; bool latch; float x; };
        const RB rb[2] = {{"RUN", EC::RUN_PARAM, EC::RUN_INPUT, true, 237.f}, {"RESET", EC::RESET_PARAM, EC::RESET_INPUT, false, 308.f}};
        for (int i = 0; i < 2; i++) {
            FsWord* b = createParam<FsWord>(uv(rb[i].x - 29.5f, yL - 15.f), module, rb[i].param);
            b->box.size = uv(59.f, 29.5f);
            b->module = module; b->keyTint = true; b->keyCol = i == 0 ? nvgRGB(0x40, 0xd9, 0x66) : nvgRGB(0xff, 0x33, 0x26); b->label = rb[i].label; b->latch = rb[i].latch; b->green = i == 0; b->jack = rb[i].jack; b->fontSize = 6.5f;
            addParam(b);
            in(rb[i].x, rb[i].jack);
        }
        struct JK { const char* label; int id; };
        const JK jk[5] = {{"REC", EC::REC_INPUT}, {"PLAY", EC::PLAY_INPUT}, {"ONCE", EC::ONCE_INPUT}, {"UNDO", EC::UNDO_INPUT}, {"CLEAR", EC::CLEAR_INPUT}};
        for (int i = 0; i < 5; i++) { label(403.f + 56.f * i, yL, jk[i].label); in(403.f + 56.f * i, jk[i].id); }
        label(717.f, 637.f, "MASTER");
        knob(717.f, 683.f, EC::MASTER_PARAM, 1.f, true);
        PTOutPlate* op = createWidget<PTOutPlate>(uv(780.f, 636.f));
        op->lift = 22; op->darkCard = true;
        op->box.size = uv(116.f, 79.f);
        addChild(op);
        label(808.f, yL, "L"); label(838.f, yL, "OUT"); label(868.f, yL, "R");
        for (int i = 0; i < 2; i++) addOutput(createOutputCentered<SmallJack>(uv(808.f + 60.f * i, yJ), module, EC::OUT_L_OUTPUT + i));
        oled::redirectRun(this, EC::RUN_PARAM, EC::RUNBTN_PARAM);
    }

    void step() override {
        EC* m = getModule<EC>();
        if (undoCell) undoCell->label = m && m->looper.undone ? "REDO" : "UNDO";
        if (m) for (int i = 0; i < kEchoPanelSlots; i++) if (slotCell[i]) slotCell[i]->keyTint = m->slotUsed[i];
        ModuleWidget::step();
    }

    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);
        EC* m0 = getModule<EC>();
        if (!m0) return;
        const int64_t mid = m0->id;
        auto M = [mid]() { return dynamic_cast<EC*>(APP->engine->getModule(mid)); };
        menu->addChild(new MenuSeparator);
        menu->addChild(createSubmenuItem("Built-in presets", "", [=](Menu* sub) {
            for (int b = 1; b < kBanks; b++)
                sub->addChild(createSubmenuItem(kBankName[b], "", [=](Menu* list) {
                    for (int i = 0; i < kGenreN; i++)
                        list->addChild(createCheckMenuItem(kGenre[b - 1][i].name, "",
                            [=]() { EC* m = M(); return m && m->bank() == b && m->curBank == b && m->curSlot == i; },
                            [=]() { if (EC* m = M()) m->presetReq = b * 16 + i; }));
                }));
        }));
        for (int s = kEchoPanelSlots; s < EC::kSlots; s++)
            if (m0->slotUsed[s])
                menu->addChild(createCheckMenuItem(string::f("My preset %d (from MTX-ECHO)", s + 1), "",
                    [=]() { EC* m = M(); return m && m->bank() == 0 && m->curBank == 0 && m->curSlot == s; },
                    [=]() { if (EC* m = M()) m->presetReq = s; }));
        menu->addChild(createIndexSubmenuItem("Clock pulse length", {kClockDivName[0], kClockDivName[1], kClockDivName[2]},
                                              [=]() { EC* m = M(); return m ? m->clockDiv : 0; }, [=](int i) { if (EC* m = M()) m->clockDiv = i; }));
        menu->addChild(createBoolMenuItem("Trails on bypass", "", [=]() { EC* m = M(); return m && m->trails; }, [=](bool v) { if (EC* m = M()) m->trails = v; }));
    }
};

}

Model* modelSynTHBloKEcho = createModel<WithLight<SynTHBloKEcho>, SynTHBloKEchoWidget>("Echo");
