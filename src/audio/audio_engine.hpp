#pragma once
// =============================================================================
// src/audio/audio_engine.hpp — 4-Bus Real-Time Procedural miniaudio Synthesizer
// =============================================================================
// 1. State Invariants:
//    - Four independent audio buses: BGM (institutional ambient), Fluid
//      (grazing wall hiss + pit low-pass bubble), Masking (dryer/flush/drill/
//      Square-Dance lo-fi melody), and UI/Comedy one-shots (ding, shoe slap,
//      cough, sneeze, door bonk, cringe slide).
//    - Audio callback NEVER allocates heap memory, NEVER locks a mutex, and
//      NEVER touches SDL/GL state. All parameters cross via lock-free atomics.
// 2. Ownership & Boundaries:
//    - Owns `ma_device`; cleanly starts/stops on desktop and resumes cleanly
//      on WebAudio user-gesture callbacks (including iOS Safari background resume).
// 3. Concurrency & Performance Contract:
//    - Real-time safe DSP at 48kHz stereo float; O(frames) with simple 1-pole
//      filters and pre-allocated 8-slot one-shot voice pool.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use std::mutex or std::vector inside audio_callback().
//    - NEVER require external WAV/MP3 assets that could fail commercial license
//      hygiene; 100% original procedural synthesis!
// =============================================================================

#include "core/acoustics.hpp"
#include "core/compat.hpp"
#include "core/game_session.hpp"
#include "core/math.hpp"

#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_WAV
#define MA_NO_FLAC
#define MA_NO_MP3
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#include <miniaudio.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace gp::audio {

enum class OneShotKind : uint8_t {
    None = 0,
    Cough,
    SneezeTelegraph,
    SneezeFire,
    FinalDropShake,
    PerfectDing,
    ShoeSlap,
    DoorBonk,
    DoorClean,
    FaucetBurst,
    FizzPop,
    BulletTimePing,
    CringeTrombone,
    QteSuccess,
    QteFail,
    AnomalyDiscover,
    OutOfOrderBuzz,
    PenClack,
    IceHiss,
    HallwayPasserby,
    OrganOops,
    TrembleTick,
    WetPantsSplash,
    DoorJammed,
    TissueGrab,
    TissueStickDry,
    TissueStickWet,
    GesturePerfect,
    GestureGreat,
    GestureMiss,
    SpeakerKickIn,
    PianoMiss,
    PickupDrink,
    PickupExtension,
    BunnyGirlChime,
    HandDryerBlast,
    LockerCreak,
    CarDoorThud,
    CarSpeedBump,
    ClueDiscover,
    AscensionChime
};

class ProceduralAudioEngine {
public:
    ~ProceduralAudioEngine() { shutdown(); }

    [[nodiscard]] bool init() noexcept {
        if (initialized_) return true;
        ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = 2;
        cfg.sampleRate = 48000;
        cfg.dataCallback = &ProceduralAudioEngine::data_callback;
        cfg.pUserData = this;

        if (ma_device_init(nullptr, &cfg, &device_) != MA_SUCCESS) {
            return false;
        }
        initialized_ = true;
        if (ma_device_start(&device_) == MA_SUCCESS) {
            started_ = true;
        }
        return true;
    }

    void resume_from_user_gesture() noexcept {
        if (!initialized_) {
            (void)init();
        }
        if (initialized_ && !started_) {
            if (ma_device_start(&device_) == MA_SUCCESS) {
                started_ = true;
            }
        }
    }

    void shutdown() noexcept {
        if (!initialized_) return;
        ma_device_uninit(&device_);
        initialized_ = false;
        started_ = false;
    }

    void set_muted(bool muted) noexcept {
        muted_.store(muted, std::memory_order_relaxed);
    }

    void set_volumes(float master, float bgm, float sfx) noexcept {
        vol_master_.store(clamp_val(master, 0.0f, 1.0f), std::memory_order_relaxed);
        vol_bgm_.store(clamp_val(bgm, 0.0f, 1.0f), std::memory_order_relaxed);
        vol_sfx_.store(clamp_val(sfx, 0.0f, 1.0f), std::memory_order_relaxed);
    }

    void sync_from_session(const SessionSnapshot& snap, const AudioCueEvents& cues) noexcept {
        const bool aiming = (snap.beat == GameBeat::Aiming);
        hiss_gain_.store(aiming ? snap.acoustics.hiss_gain : 0.0f, std::memory_order_relaxed);
        splash_gain_.store(aiming ? snap.acoustics.splash_gain : 0.0f, std::memory_order_relaxed);
        masking_strength_.store(aiming ? snap.acoustics.masking_strength : 0.0f, std::memory_order_relaxed);
        masking_source_.store(static_cast<uint32_t>(snap.acoustics.active_source), std::memory_order_relaxed);
        dark_hum_.store(snap.sound_light_dark ? 1.0f : 0.0f, std::memory_order_relaxed);
        stereo_pan_.store(clamp_val(snap.aim_yaw * 0.9f, -0.75f, 0.75f), std::memory_order_relaxed);
        urinal_style_.store(static_cast<uint32_t>(snap.active_urinal_style), std::memory_order_relaxed);
        wedding_music_.store(static_cast<uint32_t>(snap.wedding_music), std::memory_order_relaxed);
        const float clog_boost = (aiming && snap.active_urinal_condition == UrinalCondition::CloggedOverflow)
            ? clamp_val(snap.clogged_water_level, 0.0f, 1.0f) : 0.0f;
        clogged_splash_boost_.store(clog_boost, std::memory_order_relaxed);
        speaker_music_on_.store(snap.speaker_music_active ? 1u : 0u, std::memory_order_relaxed);
        speaker_track_.store(snap.speaker_track_id, std::memory_order_relaxed);
        room_reverb_scale_.store(clamp_val(snap.room_reverb_scale, 0.55f, 1.65f), std::memory_order_relaxed);
        float club_bass = 0.0f;
        if (snap.exterior_venue_kind == ExteriorVenueKind::Nightclub) {
            if (snap.player_outside_restroom) club_bass = 1.0f;
            else if (snap.lobby_door_open) club_bass = 0.34f;
        }
        nightclub_bass_.store(club_bass, std::memory_order_relaxed);
        car_active_.store((snap.in_vehicle && snap.car_present) ? 1u : 0u, std::memory_order_relaxed);
        car_rpm_.store(clamp_val(snap.car_rpm_norm, 0.0f, 1.0f), std::memory_order_relaxed);
        car_drift_.store(clamp_val(snap.car_drift_intensity, 0.0f, 1.0f), std::memory_order_relaxed);
        car_radio_static_.store(snap.car_radio_static ? 1u : 0u, std::memory_order_relaxed);
        dawn_mode_.store((snap.beat == GameBeat::DawnAscension || snap.dawn_mix > 0.5f) ? 1u : 0u, std::memory_order_relaxed);

        if (cues.cough_triggered)          trigger(OneShotKind::Cough);
        if (cues.sneeze_telegraph_started) trigger(OneShotKind::SneezeTelegraph);
        if (cues.sneeze_fired)             trigger(OneShotKind::SneezeFire);
        if (cues.final_drop_shake)         trigger(OneShotKind::FinalDropShake);
        if (cues.final_drop_perfect_ding)  trigger(OneShotKind::PerfectDing);
        if (cues.final_drop_shoe_slap)     trigger(OneShotKind::ShoeSlap);
        if (cues.door_bonk)                trigger(OneShotKind::DoorBonk);
        if (cues.door_clean_open)          trigger(OneShotKind::DoorClean);
        if (cues.faucet_burst)             trigger(OneShotKind::FaucetBurst);
        if (cues.fizz_pop)                 trigger(OneShotKind::FizzPop);
        if (cues.fly_bullet_time_ping)     trigger(OneShotKind::BulletTimePing);
        if (cues.cringe_triggered)         trigger(OneShotKind::CringeTrombone);
        if (cues.qte_success)              trigger(OneShotKind::QteSuccess);
        if (cues.qte_fail)                 trigger(OneShotKind::QteFail);
        if (cues.ceiling_anomaly_discovered) trigger(OneShotKind::AnomalyDiscover);
        if (cues.out_of_order_buzz)        trigger(OneShotKind::OutOfOrderBuzz);
        if (cues.prop_pen_clack)           trigger(OneShotKind::PenClack);
        if (cues.ice_hiss)                 trigger(OneShotKind::IceHiss);
        if (cues.hallway_passerby)         trigger(OneShotKind::HallwayPasserby);
        if (cues.wedding_organ_oops)       trigger(OneShotKind::OrganOops);
        if (cues.tremble_started)          trigger(OneShotKind::TrembleTick);
        if (cues.wet_pants_splash)         trigger(OneShotKind::WetPantsSplash);
        if (cues.door_jammed)              trigger(OneShotKind::DoorJammed);
        if (cues.tissue_grab)              trigger(OneShotKind::TissueGrab);
        if (cues.tissue_stick_dry)         trigger(OneShotKind::TissueStickDry);
        if (cues.tissue_stick_wet)         trigger(OneShotKind::TissueStickWet);
        if (cues.gesture_hit_perfect)      trigger(OneShotKind::GesturePerfect);
        if (cues.gesture_hit_great)        trigger(OneShotKind::GestureGreat);
        if (cues.gesture_miss)             trigger(OneShotKind::GestureMiss);
        if (cues.speaker_music_kicked_in)  trigger(OneShotKind::SpeakerKickIn);
        if (cues.piano_rhythm_miss)        trigger(OneShotKind::PianoMiss);
        if (cues.pickup_drink)             trigger(OneShotKind::PickupDrink);
        if (cues.pickup_extension)         trigger(OneShotKind::PickupExtension);
        if (cues.bunny_girl_chime)         trigger(OneShotKind::BunnyGirlChime);
        if (cues.hand_dryer_blast)         trigger(OneShotKind::HandDryerBlast);
        if (cues.locker_creak)             trigger(OneShotKind::LockerCreak);
        if (cues.car_door_thud)            trigger(OneShotKind::CarDoorThud);
        if (cues.car_speed_bump)           trigger(OneShotKind::CarSpeedBump);
        if (cues.clue_discovered)          trigger(OneShotKind::ClueDiscover);
        if (cues.ascension_chime)          trigger(OneShotKind::AscensionChime);
        if (cues.piano_note_midi >= static_cast<uint8_t>(kPianoMidiMin) &&
            cues.piano_note_midi <= static_cast<uint8_t>(kPianoMidiMax)) {
            trigger_piano_note(cues.piano_note_midi, cues.piano_note_velocity > 0u ? cues.piano_note_velocity : 110u);
        }
    }

    void trigger_piano_note(uint8_t midi, uint8_t velocity = 110u) noexcept {
        if (midi < static_cast<uint8_t>(kPianoMidiMin) || midi > static_cast<uint8_t>(kPianoMidiMax)) return;
        const uint32_t slot = piano_queue_cursor_.fetch_add(1u, std::memory_order_relaxed) % kMaxPianoQueue;
        const uint32_t packed = (static_cast<uint32_t>(velocity) << 8u) | static_cast<uint32_t>(midi);
        pending_piano_notes_[slot].store(packed, std::memory_order_release);
    }

    void trigger(OneShotKind kind) noexcept {
        const uint32_t slot = trigger_cursor_.fetch_add(1u, std::memory_order_relaxed) % kMaxVoices;
        pending_triggers_[slot].store(static_cast<uint32_t>(kind), std::memory_order_release);
    }

private:
    static constexpr std::size_t kMaxVoices = 8;
    static constexpr std::size_t kMaxPianoVoices = 12;
    static constexpr std::size_t kMaxPianoQueue = 16;
    static constexpr std::size_t kReverbBufSize = 4096;

    struct Voice {
        OneShotKind kind{OneShotKind::None};
        float time{0.0f};
        float duration{0.25f};
        float phase{0.0f};
    };

    struct PianoVoice {
        bool active{false};
        float freq{440.0f};
        float phase{0.0f};
        float time{0.0f};
        float decay_rate{2.0f};
        float gain{0.0f};
    };

    static void data_callback(ma_device* dev, void* output, const void*, ma_uint32 frame_count) noexcept {
        auto* self = static_cast<ProceduralAudioEngine*>(dev->pUserData);
        auto* out = static_cast<float*>(output);
        self->render_block(out, frame_count, static_cast<float>(dev->sampleRate));
    }

    inline float fast_white_noise() noexcept {
        noise_state_ = noise_state_ * 1664525u + 1013904223u;
        return static_cast<float>(static_cast<int32_t>(noise_state_)) * (1.0f / 2147483648.0f);
    }

    void render_block(float* out, ma_uint32 frames, float sr) noexcept {
        const bool muted = muted_.load(std::memory_order_relaxed);
        const float master = muted ? 0.0f : vol_master_.load(std::memory_order_relaxed);
        const float v_bgm = vol_bgm_.load(std::memory_order_relaxed);
        const float v_sfx = vol_sfx_.load(std::memory_order_relaxed);
        const float hiss_t = hiss_gain_.load(std::memory_order_relaxed);
        const float splash_t = splash_gain_.load(std::memory_order_relaxed);
        const float mask_t = masking_strength_.load(std::memory_order_relaxed);
        const auto mask_src = static_cast<MaskingSource>(masking_source_.load(std::memory_order_relaxed));
        const float dark_t = dark_hum_.load(std::memory_order_relaxed);
        const float pan = stereo_pan_.load(std::memory_order_relaxed);
        const auto style_val = static_cast<UrinalStyle>(urinal_style_.load(std::memory_order_relaxed));
        const auto wed_mode = static_cast<WeddingMusicState>(wedding_music_.load(std::memory_order_relaxed));
        const float clog_boost = clogged_splash_boost_.load(std::memory_order_relaxed);
        const bool speaker_on = (speaker_music_on_.load(std::memory_order_relaxed) != 0u);
        const uint32_t speaker_trk = speaker_track_.load(std::memory_order_relaxed) % 3u;
        const float rev_scale = room_reverb_scale_.load(std::memory_order_relaxed);
        const float club_bass_t = nightclub_bass_.load(std::memory_order_relaxed);
        const bool car_on = (car_active_.load(std::memory_order_relaxed) != 0u);
        const float car_rpm = car_rpm_.load(std::memory_order_relaxed);
        const float car_drift = car_drift_.load(std::memory_order_relaxed);
        const bool radio_static_on = (car_radio_static_.load(std::memory_order_relaxed) != 0u);
        const bool dawn_on = (dawn_mode_.load(std::memory_order_relaxed) != 0u);

        if (wed_mode != prev_wedding_music_) {
            prev_wedding_music_ = wed_mode;
            wedding_music_time_ = 0.0f;
        }

        // Drain lock-free 88-key polyphonic piano note queue (exact equal-temperament f = 440 * 2^((midi-69)/12))
        for (std::size_t q = 0; q < kMaxPianoQueue; ++q) {
            const uint32_t packed = pending_piano_notes_[q].exchange(0u, std::memory_order_acquire);
            if (packed == 0u) continue;
            const int midi = static_cast<int>(packed & 0xFFu);
            const float vel = clamp_val(static_cast<float>((packed >> 8u) & 0xFFu) / 127.0f, 0.25f, 1.0f);
            auto& pv = piano_voices_[piano_voice_cursor_];
            piano_voice_cursor_ = (piano_voice_cursor_ + 1u) % kMaxPianoVoices;
            pv.active = true;
            pv.freq = piano_midi_to_freq(midi);
            pv.phase = 0.0f;
            pv.time = 0.0f;
            // Bass strings ring longer (~2.4s), high treble strings decay briskly (~0.65s)
            const float norm_pitch = clamp_val(static_cast<float>(midi - kPianoMidiMin) / 87.0f, 0.0f, 1.0f);
            pv.decay_rate = 1.45f + norm_pitch * 3.85f;
            pv.gain = 0.26f * vel * (1.0f - 0.22f * norm_pitch);
        }

        // Drain lock-free one-shot queue
        for (std::size_t i = 0; i < kMaxVoices; ++i) {
            const uint32_t k = pending_triggers_[i].exchange(0u, std::memory_order_acquire);
            if (k != 0u) {
                auto& v = voices_[i];
                v.kind = static_cast<OneShotKind>(k);
                v.time = 0.0f;
                v.phase = 0.0f;
                switch (v.kind) {
                    case OneShotKind::PerfectDing:     v.duration = 0.75f; break;
                    case OneShotKind::CringeTrombone:  v.duration = 0.90f; break;
                    case OneShotKind::SneezeFire:      v.duration = 0.42f; break;
                    case OneShotKind::SneezeTelegraph: v.duration = 0.35f; break;
                    case OneShotKind::BulletTimePing:  v.duration = 0.45f; break;
                    case OneShotKind::AnomalyDiscover: v.duration = 0.56f; break;
                    case OneShotKind::OutOfOrderBuzz:  v.duration = 0.34f; break;
                    case OneShotKind::PenClack:        v.duration = 0.11f; break;
                    case OneShotKind::IceHiss:         v.duration = 0.22f; break;
                    case OneShotKind::HallwayPasserby: v.duration = 1.15f; break;
                    case OneShotKind::OrganOops:       v.duration = 0.52f; break;
                    case OneShotKind::TrembleTick:     v.duration = 0.42f; break;
                    case OneShotKind::WetPantsSplash:  v.duration = 0.65f; break;
                    case OneShotKind::DoorJammed:      v.duration = 0.28f; break;
                    case OneShotKind::TissueGrab:      v.duration = 0.14f; break;
                    case OneShotKind::TissueStickDry:  v.duration = 0.10f; break;
                    case OneShotKind::TissueStickWet:  v.duration = 0.18f; break;
                    case OneShotKind::GesturePerfect:  v.duration = 0.34f; break;
                    case OneShotKind::GestureGreat:    v.duration = 0.24f; break;
                    case OneShotKind::GestureMiss:     v.duration = 0.18f; break;
                    case OneShotKind::SpeakerKickIn:   v.duration = 0.42f; break;
                    case OneShotKind::PianoMiss:       v.duration = 0.16f; break;
                    case OneShotKind::PickupDrink:     v.duration = 0.34f; break;
                    case OneShotKind::PickupExtension: v.duration = 0.38f; break;
                    case OneShotKind::BunnyGirlChime:  v.duration = 0.36f; break;
                    case OneShotKind::HandDryerBlast:  v.duration = 0.95f; break;
                    case OneShotKind::LockerCreak:     v.duration = 0.28f; break;
                    case OneShotKind::CarDoorThud:     v.duration = 0.22f; break;
                    case OneShotKind::CarSpeedBump:    v.duration = 0.26f; break;
                    case OneShotKind::ClueDiscover:    v.duration = 0.72f; break;
                    case OneShotKind::AscensionChime:  v.duration = 1.40f; break;
                    default:                           v.duration = 0.24f; break;
                }
            }
        }

        const float inv_sr = 1.0f / (sr > 1000.0f ? sr : 48000.0f);
        const float pan_l = std::sqrt(0.5f * (1.0f - pan));
        const float pan_r = std::sqrt(0.5f * (1.0f + pan));

        for (ma_uint32 i = 0; i < frames; ++i) {
            const float n = fast_white_noise();
            bgm_time_ += inv_sr;

            // Smooth gains to prevent zipper clicks
            s_hiss_ += (hiss_t - s_hiss_) * 0.004f;
            s_splash_ += (splash_t - s_splash_) * 0.004f;
            s_mask_ += (mask_t - s_mask_) * 0.003f;

            // 1. BGM Bus: Dawn Coastal Sunrise OR Wedding Organ OR PA Speaker OR Institutional Muzak
            float bus_bgm = 0.0f;
            if (dawn_on) {
                // Peaceful Exit 8 Dawn Ascension: warm coastal ocean surf + gentle sunrise major-7th piano arpeggio!
                lp_ocean_ += (n - lp_ocean_) * 0.018f;
                const float swell = 0.45f + 0.55f * std::sin(bgm_time_ * 0.42f);
                const float ocean = lp_ocean_ * swell * 0.22f;
                static constexpr float kDawnArp[8] = {
                    261.63f, 329.63f, 392.00f, 493.88f, 523.25f, 493.88f, 392.00f, 329.63f
                };
                const float step_pos = bgm_time_ * 1.45f;
                const std::size_t idx = static_cast<std::size_t>(step_pos) & 7u;
                const float frac = step_pos - std::floor(step_pos);
                const float p_env = (frac < 0.03f ? (frac / 0.03f) : 1.0f) * std::exp(-frac * 2.6f);
                const float fp = kDawnArp[idx];
                const float piano = (std::sin(bgm_time_ * fp * kTwoPi) * 0.65f +
                                     std::sin(bgm_time_ * fp * 2.0f * kTwoPi) * 0.22f) * p_env * 0.14f;
                const float pad = (std::sin(bgm_time_ * 130.81f * kTwoPi) * 0.055f +
                                   std::sin(bgm_time_ * 196.00f * kTwoPi) * 0.040f);
                bus_bgm = (ocean + piano + pad) * std::fmax(0.45f, v_bgm);
            } else if (wed_mode != WeddingMusicState::Off) {
                wedding_music_time_ += inv_sr;
                if (wed_mode == WeddingMusicState::WeddingMarch) {
                    // Cheerful Mendelssohn-style Wedding March (triplets + bright celebratory pipe organ!)
                    static constexpr float kWedMel[16] = {
                        523.25f, 523.25f, 523.25f, 698.46f, 698.46f, 698.46f, 523.25f, 659.25f,
                        783.99f, 880.00f, 783.99f, 659.25f, 587.33f, 523.25f, 392.00f, 523.25f
                    };
                    static constexpr float kWedBass[4] = {130.81f, 174.61f, 130.81f, 196.00f};
                    const float beat_pos = wedding_music_time_ * 4.2f;
                    const std::size_t idx = static_cast<std::size_t>(beat_pos) & 15u;
                    const float frac = beat_pos - std::floor(beat_pos);
                    const float note_env = (frac < 0.05f ? (frac / 0.05f) : 1.0f) * (1.0f - frac * 0.28f);
                    const float f = kWedMel[idx];
                    const float fb = kWedBass[(idx >> 2u) & 3u];
                    const float organ =
                        0.50f * std::sin(wedding_music_time_ * f * kTwoPi) +
                        0.28f * std::sin(wedding_music_time_ * f * 2.0f * kTwoPi) +
                        0.14f * std::sin(wedding_music_time_ * f * 3.0f * kTwoPi) +
                        0.34f * std::sin(wedding_music_time_ * fb * kTwoPi) +
                        0.20f * std::sin(wedding_music_time_ * fb * 1.5f * kTwoPi);
                    bus_bgm = organ * note_env * 0.16f * std::fmax(0.45f, v_bgm);
                } else if (wed_mode == WeddingMusicState::FuneralMarch) {
                    // Solemn Chopin-style Funeral March dirge in A minor (plodding somber pipe organ!)
                    static constexpr float kFunMel[12] = {
                        220.00f, 220.00f, 220.00f, 220.00f,
                        261.63f, 246.94f, 246.94f, 220.00f,
                        220.00f, 207.65f, 220.00f, 220.00f
                    };
                    const float beat_pos = wedding_music_time_ * 2.15f;
                    const std::size_t idx = static_cast<std::size_t>(beat_pos) % 12u;
                    const float frac = beat_pos - std::floor(beat_pos);
                    const float note_env = (frac < 0.07f ? (frac / 0.07f) : 1.0f) * (1.0f - frac * 0.35f);
                    const float f = kFunMel[idx];
                    const float organ =
                        0.55f * std::sin(wedding_music_time_ * f * kTwoPi) +
                        0.24f * std::sin(wedding_music_time_ * f * 0.5f * kTwoPi) +
                        0.16f * std::sin(wedding_music_time_ * f * 3.0f * kTwoPi) +
                        0.32f * std::sin(wedding_music_time_ * 110.0f * kTwoPi);
                    bus_bgm = organ * note_env * 0.17f * std::fmax(0.45f, v_bgm);
                }
                // OopsPause leaves bus_bgm cleanly silent so OrganOops clunk pops comedically!
            } else if (speaker_on) {
                // Upbeat Restroom PA Speaker Music (3 distinct procedural tracks + punchy tiled-room beat!)
                const float bpm = (speaker_trk == 1u) ? 138.0f : ((speaker_trk == 2u) ? 116.0f : 124.0f);
                const float beat_pos = bgm_time_ * (bpm / 60.0f);
                const float beat_frac = beat_pos - std::floor(beat_pos);
                const std::size_t step16 = static_cast<std::size_t>(beat_pos * 2.0f) & 15u;

                // Four-on-the-floor kick + crisp off-beat hi-hat
                const float kick_f = 135.0f * std::exp(-beat_frac * 18.0f) + 46.0f;
                const float kick = std::sin(beat_frac * kick_f * kTwoPi * 0.18f) * std::exp(-beat_frac * 12.0f) * 0.36f;
                const float hat_t = std::fmod(beat_pos + 0.5f, 1.0f);
                const float hat = n * std::exp(-hat_t * 44.0f) * 0.10f;

                static constexpr float kTrackMel[3][16] = {
                    // Track 0: Disco Tile Bounce (C major pentatonic groove)
                    {523.25f, 659.25f, 783.99f, 659.25f, 880.00f, 783.99f, 659.25f, 587.33f,
                     523.25f, 587.33f, 659.25f, 783.99f, 1046.5f, 880.00f, 783.99f, 659.25f},
                    // Track 1: Eurobeat Flush Rush (D minor high-energy synth lead)
                    {587.33f, 698.46f, 880.00f, 783.99f, 698.46f, 659.25f, 587.33f, 880.00f,
                     1046.5f, 880.00f, 783.99f, 698.46f, 659.25f, 587.33f, 523.25f, 659.25f},
                    // Track 2: Groovy Restroom Jazz-Pop Stabs (F major 7 bounce)
                    {349.23f, 440.00f, 523.25f, 659.25f, 587.33f, 523.25f, 440.00f, 392.00f,
                     349.23f, 523.25f, 659.25f, 698.46f, 659.25f, 587.33f, 523.25f, 440.00f}
                };
                static constexpr float kTrackBass[3][4] = {
                    {130.81f, 146.83f, 164.81f, 196.00f},
                    {146.83f, 130.81f, 116.54f, 130.81f},
                    {174.61f, 164.81f, 146.83f, 130.81f}
                };
                const float f_mel = kTrackMel[speaker_trk][step16];
                const float f_bas = kTrackBass[speaker_trk][(step16 >> 2u) & 3u];
                const float step_frac = std::fmod(beat_pos * 2.0f, 1.0f);
                const float mel_env = (step_frac < 0.04f ? (step_frac / 0.04f) : 1.0f) * std::exp(-step_frac * 2.4f);
                const float lead = (std::sin(bgm_time_ * f_mel * kTwoPi) * 0.65f +
                                    std::sin(bgm_time_ * f_mel * 2.0f * kTwoPi) * 0.25f) * mel_env * 0.26f;
                const float bass = (std::sin(bgm_time_ * f_bas * kTwoPi) * 0.72f +
                                    std::sin(bgm_time_ * f_bas * 2.0f * kTwoPi) * 0.22f) * 0.22f;
                bus_bgm = (kick + hat + lead + bass) * std::fmax(0.45f, v_bgm);
            } else {
                const float hum = (0.014f + 0.018f * dark_t) *
                                  (std::sin(bgm_time_ * 60.0f * kTwoPi) * 0.6f +
                                   std::sin(bgm_time_ * 120.0f * kTwoPi) * 0.4f);
                const float chord_env = 0.5f + 0.5f * std::sin(bgm_time_ * 0.45f);
                const float muzak = 0.016f * chord_env *
                                    (std::sin(bgm_time_ * 261.63f * kTwoPi) +
                                     0.7f * std::sin(bgm_time_ * 329.63f * kTwoPi) +
                                     0.5f * std::sin(bgm_time_ * 392.00f * kTwoPi));
                float club_leak = 0.0f;
                if (club_bass_t > 0.01f) {
                    // Pulsing muffled Cyber Nightclub house bass leaking from the Neon Lounge!
                    const float cbeat = bgm_time_ * (126.0f / 60.0f);
                    const float cfrac = cbeat - std::floor(cbeat);
                    const float sub = std::sin(bgm_time_ * 64.0f * kTwoPi) * std::exp(-cfrac * 6.5f) * 0.22f;
                    const std::size_t cstep = static_cast<std::size_t>(cbeat) & 3u;
                    static constexpr float kClubNotes[4] = {110.0f, 130.81f, 146.83f, 98.0f};
                    const float pad = std::sin(bgm_time_ * kClubNotes[cstep] * kTwoPi) * 0.07f;
                    club_leak = (sub + pad) * club_bass_t;
                }
                bus_bgm = (hum + muzak + club_leak) * v_bgm;
            }

            // 2. Fluid Bus: high-passed porcelain hiss + low-passed water pit bubble splash + style/clogged timbre
            lp_hiss_ += (n - lp_hiss_) * 0.28f;
            const float hp_hiss = (n - lp_hiss_) * 0.55f;
            lp_splash_ += (n - lp_splash_) * 0.075f;
            const float bubble_mod = 0.72f + 0.28f * std::sin(bgm_time_ * 34.0f + lp_splash_ * 9.0f);
            float style_timbre = 0.0f;
            if (style_val == UrinalStyle::StainlessSteel) {
                const float metal_ring =
                    std::sin(bgm_time_ * 1940.0f * kTwoPi) * 0.55f +
                    std::sin(bgm_time_ * 2890.0f * kTwoPi) * 0.45f;
                style_timbre = metal_ring * (s_hiss_ * 0.14f + s_splash_ * 0.10f) * (0.65f + 0.35f * std::fabs(hp_hiss));
            } else if (style_val == UrinalStyle::VintageTrough) {
                const float trough_res = std::sin(bgm_time_ * 208.0f * kTwoPi) * 0.11f * (s_splash_ + s_hiss_ * 0.4f);
                style_timbre = trough_res;
            }
            const float heavy_clog_mult = 1.0f + clog_boost * 0.75f;
            const float bus_fluid = (hp_hiss * s_hiss_ * 0.42f + lp_splash_ * bubble_mod * s_splash_ * 0.85f * heavy_clog_mult + style_timbre) * v_sfx;

            // 3. Masking Bus: dryer roar / flush / drill / Square-Dance lo-fi aerobics chiptune!
            float bus_mask = 0.0f;
            if (s_mask_ > 0.005f) {
                lp_mask_ += (n - lp_mask_) * 0.16f;
                if (mask_src == MaskingSource::SquareDanceDryer) {
                    // Hilarious upbeat pentatonic square-dance chiptune!
                    static constexpr float kNotes[8] = {523.25f, 587.33f, 659.25f, 783.99f, 659.25f, 880.0f, 783.99f, 659.25f};
                    const std::size_t step = static_cast<std::size_t>(bgm_time_ * 6.5f) & 7u;
                    const float sq = std::sin(bgm_time_ * kNotes[step] * kTwoPi) > 0.0f ? 0.14f : -0.14f;
                    bus_mask = (sq + lp_mask_ * 0.22f) * s_mask_ * v_sfx;
                } else if (mask_src == MaskingSource::StreetDrill) {
                    const float buzz = std::sin(bgm_time_ * 42.0f * kTwoPi) > 0.0f ? 0.18f : -0.18f;
                    bus_mask = (buzz + lp_mask_ * 0.35f) * s_mask_ * v_sfx;
                } else if (mask_src == MaskingSource::SpeakerMusic) {
                    // Speaker music itself is synthesized on bus_bgm
                    bus_mask = 0.0f;
                } else {
                    const float turbine = std::sin(bgm_time_ * 185.0f * kTwoPi) * 0.08f;
                    bus_mask = (lp_mask_ * 0.55f + turbine) * s_mask_ * v_sfx;
                }
            }

            // 4. UI / Comedy One-Shots Bus
            float bus_ui = 0.0f;
            for (auto& v : voices_) {
                if (v.kind == OneShotKind::None) continue;
                v.time += inv_sr;
                if (v.time >= v.duration) {
                    v.kind = OneShotKind::None;
                    continue;
                }
                const float env = 1.0f - (v.time / v.duration);
                float sample = 0.0f;
                switch (v.kind) {
                    case OneShotKind::PerfectDing:
                        sample = (std::sin(v.time * 1318.5f * kTwoPi) + 0.5f * std::sin(v.time * 2637.0f * kTwoPi)) * env * env * 0.30f;
                        break;
                    case OneShotKind::ShoeSlap:
                        sample = n * env * env * 0.48f * (v.time < 0.06f ? 1.0f : 0.2f);
                        break;
                    case OneShotKind::Cough:
                        sample = n * std::sin((v.time / v.duration) * kPi) * 0.36f;
                        break;
                    case OneShotKind::SneezeTelegraph:
                        sample = std::sin(v.time * (320.0f + v.time * 480.0f) * kTwoPi) * env * 0.14f;
                        break;
                    case OneShotKind::SneezeFire:
                        sample = (n * 0.55f + std::sin(v.time * 240.0f * kTwoPi) * 0.25f) * env * 0.52f;
                        break;
                    case OneShotKind::DoorBonk:
                        sample = std::sin(v.time * (145.0f - v.time * 220.0f) * kTwoPi) * env * env * 0.45f;
                        break;
                    case OneShotKind::DoorClean:
                        sample = std::sin(v.time * (440.0f + v.time * 660.0f) * kTwoPi) * env * 0.22f;
                        break;
                    case OneShotKind::BulletTimePing:
                        sample = std::sin(v.time * (880.0f - v.time * 750.0f) * kTwoPi) * env * 0.26f;
                        break;
                    case OneShotKind::CringeTrombone: {
                        const float f = 220.0f - v.time * 110.0f;
                        sample = (std::sin(v.time * f * kTwoPi) + 0.4f * std::sin(v.time * f * 2.0f * kTwoPi)) * env * 0.28f;
                        break;
                    }
                    case OneShotKind::QteSuccess:
                        sample = std::sin(v.time * 880.0f * kTwoPi) * env * 0.24f;
                        break;
                    case OneShotKind::QteFail:
                        sample = std::sin(v.time * 165.0f * kTwoPi) * env * 0.30f;
                        break;
                    case OneShotKind::FizzPop:
                        sample = (n * 0.3f + std::sin(v.time * 1600.0f * kTwoPi) * 0.2f) * env * env * 0.22f;
                        break;
                    case OneShotKind::AnomalyDiscover: {
                        // Bright ascending 3-note crystalline discovery chime (E5 -> B5 -> E6)
                        const float freq = (v.time < 0.14f) ? 659.25f : ((v.time < 0.28f) ? 987.77f : 1318.51f);
                        sample = (std::sin(v.time * freq * kTwoPi) + 0.35f * std::sin(v.time * freq * 2.0f * kTwoPi)) * env * 0.26f;
                        break;
                    }
                    case OneShotKind::OutOfOrderBuzz: {
                        // Comedic dull double-buzz caution rejection
                        const float gate = (v.time < 0.13f || v.time > 0.18f) ? 1.0f : 0.0f;
                        const float sq = std::sin(v.time * 138.0f * kTwoPi) > 0.0f ? 0.24f : -0.24f;
                        sample = sq * gate * env;
                        break;
                    }
                    case OneShotKind::PenClack:
                        // Crisp hollow plastic pen tumble tap on porcelain
                        sample = (std::sin(v.time * 1480.0f * kTwoPi) * 0.5f + n * 0.35f) * env * env * 0.24f;
                        break;
                    case OneShotKind::IceHiss:
                        // Soft warm-stream-on-ice steam hiss
                        sample = hp_hiss * std::sin((v.time / v.duration) * kPi) * 0.28f;
                        break;
                    case OneShotKind::HallwayPasserby: {
                        // Soft heel footsteps + distant muffled hallway chatter
                        const float step_p = std::fmod(v.time, 0.28f);
                        const float click = (step_p < 0.035f) ? (n * (1.0f - step_p / 0.035f) * 0.22f) : 0.0f;
                        const float chatter = std::sin(v.time * (340.0f + 95.0f * std::sin(v.time * 17.0f)) * kTwoPi) * 0.055f;
                        sample = (click + chatter) * std::sin((v.time / v.duration) * kPi);
                        break;
                    }
                    case OneShotKind::OrganOops: {
                        // Comical record-scratch / discordant organ key clunk!
                        const float glide = 290.0f - v.time * 420.0f;
                        const float clunk = std::sin(v.time * std::fmax(65.0f, glide) * kTwoPi) +
                                            0.7f * std::sin(v.time * std::fmax(72.0f, glide * 1.07f) * kTwoPi);
                        sample = (clunk * 0.24f + n * 0.18f) * env * env;
                        break;
                    }
                    case OneShotKind::TrembleTick: {
                        // Rapid nervous shiver warble!
                        const float warble = 210.0f + 55.0f * std::sin(v.time * 42.0f * kTwoPi);
                        sample = std::sin(v.time * warble * kTwoPi) * env * 0.22f;
                        break;
                    }
                    case OneShotKind::WetPantsSplash: {
                        // Watery cartoon splash + comical sad downward slide
                        const float slide_f = 340.0f - v.time * 260.0f;
                        sample = (lp_splash_ * 0.65f + std::sin(v.time * std::fmax(90.0f, slide_f) * kTwoPi) * 0.20f) * env;
                        break;
                    }
                    case OneShotKind::DoorJammed: {
                        // Stiff double metallic doorstop rattle!
                        const float hit1 = (v.time < 0.08f) ? 1.0f : 0.0f;
                        const float hit2 = (v.time > 0.12f && v.time < 0.21f) ? 0.85f : 0.0f;
                        sample = (std::sin(v.time * 165.0f * kTwoPi) * 0.30f + n * 0.25f) * (hit1 + hit2) * env;
                        break;
                    }
                    case OneShotKind::TissueGrab:
                        // Crisp short dry paper rustle
                        sample = hp_hiss * std::sin((v.time / v.duration) * kPi) * 0.34f;
                        break;
                    case OneShotKind::TissueStickDry:
                        // Light dry paper pat
                        sample = (hp_hiss * 0.25f + std::sin(v.time * 380.0f * kTwoPi) * 0.14f) * env * env;
                        break;
                    case OneShotKind::TissueStickWet: {
                        // Classic soggy wet-tissue "SCHLUP / SPLAT" against tile!
                        const float thump = std::sin(v.time * (260.0f - v.time * 700.0f) * kTwoPi) * 0.34f;
                        sample = (thump + lp_splash_ * 0.55f + n * 0.24f * (v.time < 0.04f ? 1.0f : 0.25f)) * env;
                        break;
                    }
                    case OneShotKind::GesturePerfect: {
                        // Bright arcade chord sparkle (C6 -> G6)
                        const float f1 = (v.time < 0.10f) ? 1046.50f : 1567.98f;
                        sample = (std::sin(v.time * f1 * kTwoPi) * 0.6f + std::sin(v.time * f1 * 1.5f * kTwoPi) * 0.3f) * env * 0.28f;
                        break;
                    }
                    case OneShotKind::GestureGreat:
                        sample = std::sin(v.time * 880.0f * kTwoPi) * env * 0.24f;
                        break;
                    case OneShotKind::GestureMiss:
                    case OneShotKind::PianoMiss:
                        sample = std::sin(v.time * (185.0f - v.time * 160.0f) * kTwoPi) * env * 0.22f;
                        break;
                    case OneShotKind::SpeakerKickIn: {
                        // PA speaker feedback pop + ascending synth sweep!
                        const float sw = 280.0f + v.time * 1400.0f;
                        sample = (std::sin(v.time * sw * kTwoPi) * 0.24f + n * (v.time < 0.04f ? 0.30f : 0.02f)) * env;
                        break;
                    }
                    case OneShotKind::PickupDrink: {
                        // Fizzy gulp + bright ascending refreshment pop!
                        const float f = 460.0f + v.time * 1100.0f;
                        sample = (std::sin(v.time * f * kTwoPi) * 0.24f + n * 0.14f * (v.time < 0.08f ? 1.0f : 0.15f)) * env;
                        break;
                    }
                    case OneShotKind::PickupExtension: {
                        // Cool minty relief chime (G5 -> C6)
                        const float f = (v.time < 0.14f) ? 783.99f : 1046.50f;
                        sample = (std::sin(v.time * f * kTwoPi) * 0.24f + 0.12f * std::sin(v.time * f * 2.0f * kTwoPi)) * env;
                        break;
                    }
                    case OneShotKind::BunnyGirlChime: {
                        // Playful cocktail-glass clink + sparkle bell (A5 -> E6)
                        const float f = (v.time < 0.12f) ? 880.00f : 1318.51f;
                        sample = (std::sin(v.time * f * kTwoPi) * 0.22f + 0.14f * std::sin(v.time * f * 2.5f * kTwoPi)) * env;
                        break;
                    }
                    case OneShotKind::HandDryerBlast: {
                        // High-velocity warm restroom hand-dryer turbine whoosh!
                        const float ramp = (v.time < 0.10f) ? (v.time / 0.10f) : 1.0f;
                        const float whine = std::sin(v.time * (340.0f + 180.0f * ramp) * kTwoPi) * 0.12f;
                        sample = (lp_mask_ * 0.45f + hp_hiss * 0.38f + whine) * ramp * env;
                        break;
                    }
                    case OneShotKind::LockerCreak: {
                        // Retro steel locker latch click + metallic hinge swing!
                        const float clank = (v.time < 0.035f) ? (n * 0.32f + std::sin(v.time * 420.0f * kTwoPi) * 0.24f) : 0.0f;
                        const float creak = std::sin(v.time * (290.0f + v.time * 480.0f) * kTwoPi) * 0.14f * env;
                        sample = (clank + creak) * env;
                        break;
                    }
                    case OneShotKind::CarDoorThud: {
                        // Solid sports-coupe door latch thump!
                        const float f = 118.0f * std::exp(-v.time * 16.0f) + 38.0f;
                        sample = (std::sin(v.time * f * kTwoPi) * 0.42f + n * (v.time < 0.025f ? 0.24f : 0.02f)) * env * env;
                        break;
                    }
                    case OneShotKind::CarSpeedBump: {
                        // Dual-axle suspension thump-thump!
                        const float t2 = (v.time > 0.085f) ? (v.time - 0.085f) : v.time;
                        const float thump = std::sin(t2 * 92.0f * kTwoPi) * std::exp(-t2 * 22.0f) * 0.42f;
                        sample = thump * env;
                        break;
                    }
                    case OneShotKind::ClueDiscover: {
                        // Eerie-crystalline 3-note Urban Anomaly chime (D5 -> A5 -> C#6)
                        const float f = (v.time < 0.18f) ? 587.33f : ((v.time < 0.38f) ? 880.00f : 1108.73f);
                        sample = (std::sin(v.time * f * kTwoPi) * 0.24f + std::sin(v.time * f * 2.0f * kTwoPi) * 0.10f) * env;
                        break;
                    }
                    case OneShotKind::AscensionChime: {
                        // Luminous warm sunrise C-major-9 harmonic swell!
                        const float attack = (v.time < 0.12f) ? (v.time / 0.12f) : 1.0f;
                        const float chord =
                            std::sin(v.time * 523.25f * kTwoPi) * 0.36f +
                            std::sin(v.time * 659.25f * kTwoPi) * 0.28f +
                            std::sin(v.time * 783.99f * kTwoPi) * 0.22f +
                            std::sin(v.time * 1174.66f * kTwoPi) * 0.16f;
                        sample = chord * attack * env * 0.30f;
                        break;
                    }
                    default:
                        sample = std::sin(v.time * 520.0f * kTwoPi) * env * 0.18f;
                        break;
                }
                bus_ui += sample * v_sfx;
            }

            // 5. Polyphonic 88-Key Restroom Piano Bus (warm harmonic decay + tiled restroom short reverb!)
            float bus_piano = 0.0f;
            for (auto& pv : piano_voices_) {
                if (!pv.active) continue;
                pv.time += inv_sr;
                const float env = std::exp(-pv.time * pv.decay_rate);
                if (env < 0.0018f) {
                    pv.active = false;
                    continue;
                }
                const float attack = (pv.time < 0.004f) ? (pv.time / 0.004f) : 1.0f;
                const float bright = std::exp(-pv.time * (pv.decay_rate * 2.4f + 2.5f));
                const float dp = pv.freq * inv_sr * kTwoPi;
                pv.phase += dp;
                if (pv.phase > kTwoPi * 1024.0f) pv.phase -= kTwoPi * 1024.0f;
                const float p = pv.phase;
                const float hammer = (pv.time < 0.009f) ? (n * (1.0f - pv.time / 0.009f) * 0.14f) : 0.0f;
                const float tone =
                    std::sin(p) * 0.62f +
                    std::sin(p * 2.0006f) * (0.28f * (0.35f + 0.65f * bright)) +
                    std::sin(p * 3.0015f) * (0.14f * bright) +
                    std::sin(p * 4.0030f) * (0.07f * bright * bright);
                bus_piano += (tone + hammer) * attack * env * pv.gain;
            }
            bus_piano *= std::fmax(0.55f, v_sfx);

            // 5b. Sports Coupe Engine, Tire Drift Screech & Stage 1+ Radio Static Bus
            float bus_car = 0.0f;
            if (car_on) {
                const float eng_f = 58.0f + car_rpm * 195.0f;
                car_phase_ += eng_f * inv_sr * kTwoPi;
                if (car_phase_ > kTwoPi * 1024.0f) car_phase_ -= kTwoPi * 1024.0f;
                const float eng =
                    std::sin(car_phase_) * 0.45f +
                    std::sin(car_phase_ * 2.0f) * 0.32f +
                    std::sin(car_phase_ * 3.0f) * 0.16f +
                    std::sin(car_phase_ * 0.5f) * 0.20f;
                bus_car += eng * (0.075f + 0.095f * car_rpm) * v_sfx;
                if (car_drift > 0.08f) {
                    const float screech = (std::sin(bgm_time_ * (980.0f + 180.0f * car_drift) * kTwoPi) * 0.45f +
                                           hp_hiss * 0.55f) * car_drift * 0.18f * v_sfx;
                    bus_car += screech;
                }
                if (radio_static_on) {
                    bus_car += hp_hiss * 0.12f * v_sfx;
                }
            }

            // Tiled-restroom stereo delay tap scaled by FloorPlanSpec reverb_scale (boomy NarrowCorridor vs airy OpenScenic!)
            const float wet_in = bus_piano + bus_fluid * 0.20f * rev_scale + (speaker_on ? bus_bgm * 0.35f : 0.0f);
            const float tap_l = reverb_buf_[(reverb_cursor_ + kReverbBufSize - 1960u) & (kReverbBufSize - 1u)];
            const float tap_r = reverb_buf_[(reverb_cursor_ + kReverbBufSize - 3180u) & (kReverbBufSize - 1u)];
            const float fb = clamp_val(0.22f * rev_scale, 0.14f, 0.34f);
            const float wet_out = clamp_val(0.22f * rev_scale, 0.14f, 0.36f);
            reverb_buf_[reverb_cursor_] = wet_in + fb * (tap_l + tap_r);
            reverb_cursor_ = (reverb_cursor_ + 1u) & (kReverbBufSize - 1u);

            // Simple tiled-room stereo mix + soft limiter
            const float mono_env = bus_bgm + bus_mask + bus_ui + bus_piano + bus_car;
            const float l = std::tanh((mono_env + tap_l * wet_out + bus_fluid * pan_l * 1.4f) * master);
            const float r = std::tanh((mono_env + tap_r * wet_out + bus_fluid * pan_r * 1.4f) * master);
            out[i * 2 + 0] = l;
            out[i * 2 + 1] = r;
        }
    }

    ma_device device_{};
    bool initialized_{false};
    bool started_{false};

    std::atomic<bool> muted_{false};
    std::atomic<float> vol_master_{0.85f};
    std::atomic<float> vol_bgm_{0.65f};
    std::atomic<float> vol_sfx_{0.90f};
    std::atomic<float> hiss_gain_{0.0f};
    std::atomic<float> splash_gain_{0.0f};
    std::atomic<float> masking_strength_{0.0f};
    std::atomic<uint32_t> masking_source_{0};
    std::atomic<float> dark_hum_{0.0f};
    std::atomic<float> stereo_pan_{0.0f};
    std::atomic<uint32_t> urinal_style_{0};
    std::atomic<uint32_t> wedding_music_{0};
    std::atomic<float> clogged_splash_boost_{0.0f};
    std::atomic<uint32_t> speaker_music_on_{0};
    std::atomic<uint32_t> speaker_track_{0};
    std::atomic<float> room_reverb_scale_{1.0f};
    std::atomic<float> nightclub_bass_{0.0f};
    std::atomic<uint32_t> car_active_{0};
    std::atomic<float> car_rpm_{0.0f};
    std::atomic<float> car_drift_{0.0f};
    std::atomic<uint32_t> car_radio_static_{0};
    std::atomic<uint32_t> dawn_mode_{0};

    std::atomic<uint32_t> trigger_cursor_{0};
    std::array<std::atomic<uint32_t>, kMaxVoices> pending_triggers_{};
    std::array<Voice, kMaxVoices> voices_{};

    std::atomic<uint32_t> piano_queue_cursor_{0};
    std::array<std::atomic<uint32_t>, kMaxPianoQueue> pending_piano_notes_{};
    std::array<PianoVoice, kMaxPianoVoices> piano_voices_{};
    std::size_t piano_voice_cursor_{0};
    std::array<float, kReverbBufSize> reverb_buf_{};
    std::size_t reverb_cursor_{0};

    uint32_t noise_state_{0x12345678u};
    float bgm_time_{0.0f};
    float wedding_music_time_{0.0f};
    WeddingMusicState prev_wedding_music_{WeddingMusicState::Off};
    float s_hiss_{0.0f};
    float s_splash_{0.0f};
    float s_mask_{0.0f};
    float lp_hiss_{0.0f};
    float lp_splash_{0.0f};
    float lp_mask_{0.0f};
    float lp_ocean_{0.0f};
    float car_phase_{0.0f};
};

} // namespace gp::audio
