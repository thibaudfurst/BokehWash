#pragma once

/*  Factory defaults for the BokehWash program.

    Source: the original hardware unit's operation manual, section 13 "Preset
    Program Parameters", printed page 89, PROGRAM No.40 (the patch
    this plugin is modelled on), read from a page scan and checked against an OCR.

    Factory table, with the blocks in the order the original hardware unit runs them (DIST is off):
        COMPRESSOR  THR -40dB, RAT 1/2, ATK 1.1ms, LVL +15dB
        EQUALIZER   LoG +1dB, MiG -5dB, MiF 1.0kHz, HiG 0dB, LVL 0dB
        REVERB      type Reverb->Delay: L-DLY 250.0ms, R-DLY 380.0ms, FB 72%, L/R L=R,
                    DMX 70%, RVT 3.4s, RMX 100%, LVL 0dB
        MODULATION  type Symphonic: SPED 1.6Hz, DEP 75%, MIX 55%, LVL +5dB
        CTRL1 VOLUME, CTRL2 Sym:MIX
    REVERB comes before MODULATION, which gives orderIndex = REV -> MOD.

    REV type: the arrows in the manual scan are unreliable (the OCR garbles every one),
    and the first reading of this table was Delay->Reverb. The original unit's display
    shows "R->D -> Sym" for this program, i.e. Reverb->Delay, so we follow the hardware.
    R->D and D->R share the same parameter set (DMX, RMX, ...), so the values below
    don't change with the type.

    Not represented by a parameter: EQ LVL and REV LVL (both 0dB, so nothing is
    lost), REV L/R (L=R), MOD LVL (+5dB) and the CTRL assignments. The factory table
    has no reverb HF or pre-delay for the Reverb->Delay type, so reverbHf and
    reverbPreDelayMs below are our own choices, not factory values.

    The REV block's mixes are direct/effect balances (crossfades), as on the hardware:
    RMX 100% means the block outputs only the reverb, with no dry signal. Pre-delay is
    0 ms so that the wet signal starts immediately.

    This header is the single source of truth: ChainSettings, the parameter defaults
    and the tests all read it. */

namespace bokehwash::defaults
{

// COMP
inline constexpr bool compOn = true;
inline constexpr float compThresholdDb = -40.0f;
inline constexpr int compRatioIndex = 0; // 0: 2:1, 1: 4:1, 2: 8:1, 3: INF:1  (factory RAT 1/2)
inline constexpr float compAttackMs = 1.1f;
inline constexpr float compLevelDb = 15.0f;

// EQ
inline constexpr bool eqOn = true;
inline constexpr float eqLowDb = 1.0f;
inline constexpr float eqMidDb = -5.0f;
inline constexpr float eqMidHz = 1000.0f;
inline constexpr float eqHighDb = 0.0f;

// MOD (Symphonic)
inline constexpr bool symOn = true;
inline constexpr float symSpeedHz = 1.6f;
inline constexpr float symDepthPercent = 75.0f;
inline constexpr float symMixPercent = 55.0f;

// REV (reverb -> delay)
inline constexpr bool revOn = true;
inline constexpr float delayLeftMs = 250.0f;
inline constexpr float delayRightMs = 380.0f;
inline constexpr float delayFeedbackPercent = 72.0f;
inline constexpr float delayMixPercent = 70.0f;   // factory DMX
inline constexpr float reverbTimeSeconds = 3.4f;
inline constexpr float reverbHf = 10.0f;           // not in the factory table
inline constexpr float reverbPreDelayMs = 0.0f;   // not in the factory table
inline constexpr float reverbMixPercent = 100.0f; // factory RMX: the REV block is fully wet

// Global
inline constexpr float inputDb = 0.0f; // input gain before COMP: our own control, not in the factory table
inline constexpr int orderIndex = 1; // 0: MOD -> REV, 1: REV -> MOD
inline constexpr float outputDb = 0.0f;

// Outside the program: the unit powers up on and not bypassed.
inline constexpr bool hostBypass = false;
inline constexpr bool panelBypass = false;

} // namespace bokehwash::defaults
