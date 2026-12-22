#pragma once
// =============================================================================
// src/core/ad_service.hpp — Semantic Incentivized Ad & Property-Service Seam
// =============================================================================
// 1. State Invariants:
//    - Desktop builds NEVER trigger real ads (`DesktopZeroAdService` uses
//      in-game Dignity Coins / achievements instead).
//    - Active aiming gameplay (`Beat 3`) is sacred and NEVER interrupted by ads.
//    - Emergency rescue button enforces a mandatory anti-misclick cooldown
//      (default 0.70s) and is strictly disabled in Daily Toilet mode.
//    - Offline / unfilled ads degrade gracefully with cold-humor localization
//      key `hud.ad_offline_fallback` and never freeze simulation.
// 2. Ownership & Boundaries:
//    - Abstract `IAdService` interface lives in headless core; future Android
//      JNI (AdMob) or Web portal (CrazyGames) adapters implement this thin seam.
// 3. Concurrency & Performance Contract:
//    - Before triggering any ad, caller freezes physics step, mutes audio, and
//      releases Pointer Lock; rewards are granted ONLY upon explicit Rewarded
//      callback.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER add bottom banners or interrupt mid-stream aiming.
//    - NEVER commit real ad unit IDs or credentials into Git.
// =============================================================================

#include "compat.hpp"
#include "data_models.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace gp {

enum class AdPlacement : uint8_t {
    VendingMachineDrink = 0,
    CleanerEmergencyRescue,
    ExhibitionDoubleDignity
};

enum class AdOutcome : uint8_t {
    Rewarded = 0,
    Dismissed,
    NoFillOffline,
    DisabledByPolicy
};

struct AdResult {
    AdOutcome outcome{AdOutcome::DisabledByPolicy};
    std::string fallback_loc_key{"hud.ad_offline_fallback"};
};

class IAdService {
public:
    virtual ~IAdService() = default;

    [[nodiscard]] virtual bool is_placement_available(AdPlacement placement, bool is_daily_seed) const noexcept = 0;

    // Semantic rewarded ad hook; invokes callback synchronously or asynchronously
    virtual void show_rewarded(AdPlacement placement, bool is_daily_seed, std::function<void(AdResult)> on_complete) = 0;

    // Optional ultra-restrained between-round interstitial (Android/Web portals only; no-op on Desktop)
    virtual void maybe_show_interstitial(uint32_t completed_rounds) = 0;
};

// Desktop (GitHub Releases) & GitHub Pages pure zero-ad implementation
class DesktopZeroAdService final : public IAdService {
public:
    [[nodiscard]] bool is_placement_available(AdPlacement, bool) const noexcept override {
        return false;
    }

    void show_rewarded(AdPlacement, bool, std::function<void(AdResult)> on_complete) override {
        if (on_complete) {
            on_complete(AdResult{AdOutcome::DisabledByPolicy, "hud.ad_offline_fallback"});
        }
    }

    void maybe_show_interstitial(uint32_t) override {}
};

// Configurable test / Web-portal / future Android JNI stub service
class PortalStubAdService final : public IAdService {
public:
    explicit PortalStubAdService(AdConfig cfg, bool online = true)
        : cfg_(std::move(cfg)), online_(online) {}

    void set_online(bool online) noexcept { online_ = online; }

    [[nodiscard]] bool is_placement_available(AdPlacement placement, bool is_daily_seed) const noexcept override {
        if (is_daily_seed && !cfg_.allow_in_daily_seed &&
            placement != AdPlacement::ExhibitionDoubleDignity) {
            return false;
        }
        return online_;
    }

    void show_rewarded(AdPlacement placement, bool is_daily_seed, std::function<void(AdResult)> on_complete) override {
        if (is_daily_seed && !cfg_.allow_in_daily_seed &&
            placement != AdPlacement::ExhibitionDoubleDignity) {
            if (on_complete) on_complete(AdResult{AdOutcome::DisabledByPolicy, "hud.ad_offline_fallback"});
            return;
        }
        if (!online_) {
            if (on_complete) on_complete(AdResult{AdOutcome::NoFillOffline, "hud.ad_offline_fallback"});
            return;
        }
        if (on_complete) on_complete(AdResult{AdOutcome::Rewarded, ""});
    }

    void maybe_show_interstitial(uint32_t completed_rounds) override {
        if (!online_ || cfg_.interstitial_every_n_rounds <= 0) return;
        if (completed_rounds > 0 && (completed_rounds % static_cast<uint32_t>(cfg_.interstitial_every_n_rounds) == 0u)) {
            ++interstitial_count_;
        }
    }

    [[nodiscard]] uint32_t interstitial_count() const noexcept { return interstitial_count_; }

private:
    AdConfig cfg_{};
    bool online_{true};
    uint32_t interstitial_count_{0};
};

} // namespace gp
