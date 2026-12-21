#pragma once
#include <Geode/Geode.hpp>
#include <eclipse.eclipse-menu/eclipse.hpp>
#include <thesillydoggo.qolmod/api/AntiCheat.hpp>
#include <metrose.fast-layouts/API.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace geode::prelude;

class GDXAntiCheat {
public:
    static constexpr double X_UNITS_PER_SECOND = 311.58;

    struct Stats {
        int levelId = 0;
        int attempts = 0;
        int time = 0;
        int jumps = 0;
        bool isPlatformer = false;
        bool isAuto = false;
        int levelLength = 0;
        int totalAttempts = 0;
        int totalJumps = 0;
        float endXPosition = 0.f;
    };

    // lower bound (in seconds) of the official level length categories
    static int minimumSecondsForLength(int levelLength) {
        switch (levelLength) {
            case 0: return 10;  // tiny
            case 1: return 30;  // short
            case 2: return 60;  // medium
            case 3: return 120; // long
            case 4: return 120; // xl
            default: return 0;  // platformer / unknown
        }
    }

    static bool hasInvalidAttempts(Stats const& stats) {
        return stats.attempts <= 0;
    }

    static bool hasInvalidTime(Stats const& stats) {
        return stats.time <= 0;
    }

    static bool hasNoJumps(Stats const& stats) {
        return !stats.isPlatformer && !stats.isAuto && stats.jumps == 0 && stats.time > 5;
    }

    static bool attemptsExceedLevelTotal(Stats const& stats) {
        return stats.totalAttempts > 0 && stats.attempts > stats.totalAttempts;
    }

    static bool jumpsExceedLevelTotal(Stats const& stats) {
        return stats.totalJumps > 0 && stats.jumps > stats.totalJumps;
    }

    // stays very lenient, only catches physically impossible times
    static double expectedMinimumTime(Stats const& stats) {
        if (stats.isPlatformer) return 0.0;
        double floorSeconds = static_cast<double>(minimumSecondsForLength(stats.levelLength)) * 0.5;
        if (stats.endXPosition > 0.f) {
            floorSeconds = std::max(floorSeconds, static_cast<double>(stats.endXPosition) / X_UNITS_PER_SECOND * 0.15);
        }
        return floorSeconds;
    }

    static bool isTimeTooFast(Stats const& stats) {
        double floorSeconds = expectedMinimumTime(stats);
        return floorSeconds > 0.0 && stats.time < floorSeconds;
    }

    // true if any check fails
    static bool isCheating(Stats const& stats) {
        return hasInvalidAttempts(stats)
            || hasInvalidTime(stats)
            || hasNoJumps(stats)
            || attemptsExceedLevelTotal(stats)
            || jumpsExceedLevelTotal(stats)
            || isTimeTooFast(stats)
            || eclipse::hasCheatsEnabled();
    }

    static void enableQOLModAntiCheat() {
        qolmod::api::enableAntiCheat();
    }

    static void disableQOLModAntiCheat() {
        qolmod::api::disableAntiCheat();
    }

    // fast layout anti cheat
    static bool enableFastLayoutsAntiCheat() {
        if (fl::getAntiCheat()) return false;
        fl::setAntiCheat(true);
        return true;
    }

    static void disableFastLayoutsAntiCheat() {
        fl::setAntiCheat(false);
    }
    

    // human readable list of failed checks, empty when the run looks fine
    static std::string getFlagReason(Stats const& stats) {
        std::vector<std::string> reasons;
        if (hasInvalidAttempts(stats)) reasons.push_back("attempts<=0");
        if (hasInvalidTime(stats)) reasons.push_back("time<=0");
        if (hasNoJumps(stats)) reasons.push_back("no jumps");
        if (eclipse::hasCheatsEnabled()) reasons.push_back("eclipse cheats enabled");
        if (attemptsExceedLevelTotal(stats)) {
            reasons.push_back(fmt::format("attempts {} > level total {}", stats.attempts, stats.totalAttempts));
        }
        if (jumpsExceedLevelTotal(stats)) {
            reasons.push_back(fmt::format("jumps {} > level total {}", stats.jumps, stats.totalJumps));
        }
        if (isTimeTooFast(stats)) {
            reasons.push_back(fmt::format("time {}s below expected {:.0f}s", stats.time, expectedMinimumTime(stats)));
        }

        std::string out;
        for (auto const& reason : reasons) {
            if (!out.empty()) out += "; ";
            out += reason;
        }
        return out;
    }
};
