#include <Geode/Geode.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/utils/web.hpp>
#include <dankmeme.argon/argon.hpp>
#include <arc/runtime/Runtime.hpp>
#include "../include/GDXConstant.hpp"
#include <arcticwoof.currency-reward-api/API.hpp>

using namespace geode::prelude;
using namespace gdx;
using namespace arcticwoof::currency;

// the player moves roughly 311.58 units per second at 1x speed
static constexpr double X_UNITS_PER_SECOND = 311.58;

struct CompletionStats {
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

// compares the reported stats against the level's own stats and length.
// returns an empty string when everything looks fine
static std::string buildFlagReason(CompletionStats const& stats) {
    std::vector<std::string> reasons;

    if (stats.attempts <= 0) reasons.push_back("attempts<=0");
    if (stats.time <= 0) reasons.push_back("time<=0");
    if (!stats.isPlatformer && !stats.isAuto && stats.jumps == 0 && stats.time > 5) {
        reasons.push_back("no jumps");
    }
    if (stats.totalAttempts > 0 && stats.attempts > stats.totalAttempts) {
        reasons.push_back(fmt::format("attempts {} > level total {}", stats.attempts, stats.totalAttempts));
    }
    if (stats.totalJumps > 0 && stats.jumps > stats.totalJumps) {
        reasons.push_back(fmt::format("jumps {} > level total {}", stats.jumps, stats.totalJumps));
    }

    if (!stats.isPlatformer) {
        // stay very lenient, this should only catch physically impossible times
        double floorSeconds = static_cast<double>(minimumSecondsForLength(stats.levelLength)) * 0.5;
        if (stats.endXPosition > 0.f) {
            floorSeconds = std::max(floorSeconds, static_cast<double>(stats.endXPosition) / X_UNITS_PER_SECOND * 0.15);
        }
        if (floorSeconds > 0.0 && stats.time < floorSeconds) {
            reasons.push_back(fmt::format("time {}s below expected {:.0f}s", stats.time, floorSeconds));
        }
    }

    std::string out;
    for (auto const& reason : reasons) {
        if (!out.empty()) out += "; ";
        out += reason;
    }
    return out;
}

class $modify(GDXPlayLayer, PlayLayer) {
    struct Fields {
        async::TaskHolder<> m_requestTask;
        bool m_submitted = false;
        bool m_hasPendingReward = false;
        int m_pendingReward = 0;
        int m_pendingLevelPoints = 0;
        int m_pendingLevelId = 0;
        int m_pollTicks = 0;
    };

    void levelComplete() {
        auto stats = this->collectCompletionStats();
        PlayLayer::levelComplete();
        if (stats) {
            this->submitCompletion(std::move(*stats));
        }
    }

    std::optional<CompletionStats> collectCompletionStats() {
        auto level = m_level;
        if (!level) return std::nullopt;
        if (m_isPracticeMode) return std::nullopt;
        if (m_fields->m_submitted) return std::nullopt;

        int levelId = static_cast<int>(level->m_levelID);
        // local gauntlet levels are handled by EndLevelLayer, they never reach the server
        if (!gdx::isPlayingGauntletLevel(levelId) || gdx::isLocalPlayingGauntletLevel(levelId)) {
            return std::nullopt;
        }

        // the original updates the level stats, so snapshot the run first
        CompletionStats stats;
        stats.levelId = levelId;
        stats.attempts = static_cast<int>(m_attempts);
        double attemptTime = m_attemptTime > 0.0 ? m_attemptTime : m_bestAttemptTime;
        if (attemptTime <= 0.0) attemptTime = static_cast<double>(level->m_attemptTime);
        stats.time = static_cast<int>(std::lround(attemptTime));
        stats.jumps = m_jumps > 0 ? m_jumps : static_cast<int>(level->m_jumps);
        stats.isPlatformer = m_isPlatformer;
        stats.isAuto = level->m_autoLevel;
        stats.levelLength = level->m_levelLength;
        stats.totalAttempts = static_cast<int>(level->m_attempts);
        stats.totalJumps = static_cast<int>(level->m_jumps);
        stats.endXPosition = m_endXPosition;

        m_fields->m_submitted = true;
        return stats;
    }

    void submitCompletion(CompletionStats stats) {
        auto accountData = argon::getGameAccountData();
        auto url = std::string(gdx::baseApiUrl()) + "/completeLevel";
        auto flagReason = buildFlagReason(stats);
        if (!flagReason.empty()) {
            log::info("gauntlet level {} completion flagged: {}", stats.levelId, flagReason);
        }

        matjson::Value body = matjson::Value::object();
        body["accountId"] = accountData.accountId;
        body["argonToken"] = "";
        body["levelId"] = stats.levelId;
        body["attempts"] = stats.attempts;
        body["time"] = stats.time;
        body["jumps"] = stats.jumps;
        body["isPlatformer"] = stats.isPlatformer;
        // extra client side validation data, unknown fields are ignored by the server
        body["flagged"] = !flagReason.empty();
        body["flagReason"] = flagReason;
        body["levelLength"] = stats.levelLength;
        body["levelTotalAttempts"] = stats.totalAttempts;
        body["levelTotalJumps"] = stats.totalJumps;
        body["levelEndX"] = static_cast<int>(stats.endXPosition);

        auto self = WeakRef<PlayLayer>(this);
        m_fields->m_requestTask.spawn([self = std::move(self), url = std::move(url), body = std::move(body), levelId = stats.levelId]() mutable -> arc::Future<> {
            auto token = co_await gdx::argonToken();
            if (token.empty()) {
                log::warn("Failed to get argon token for completing level");
                co_return;
            }

            body["argonToken"] = std::move(token);
            auto response = co_await utils::web::WebRequest()
                                .url(url)
                                .header("Content-Type", "application/json")
                                .bodyJSON(body)
                                .post(url);
            if (response.error() || response.cancelled() || !response.ok()) {
                log::warn("Failed to complete level: {}", gdx::getResponseMessage(response, "Unknown error"));
                co_return;
            }

            auto jsonResult = response.json();
            if (!jsonResult) {
                log::warn("Failed to parse complete level response JSON");
                co_return;
            }

            auto result = std::move(jsonResult).unwrap();
            if (!result["success"].asBool().unwrapOr(false)) {
                log::warn("Complete level request was not successful");
                co_return;
            }

            auto rewardValue = result["reward"].asInt().unwrapOr(0);
            auto levelPointsValue = result["levelPoints"].asInt().unwrapOr(0);
            co_await async::waitForMainThread([self, rewardValue, levelPointsValue, levelId] {
                auto playLayer = self.lock();
                if (!playLayer) return;

                auto completedLevels = loadCompletedGauntletLevels(false);
                if (!completedLevels.contains(levelId)) {
                    completedLevels.insert(levelId);
                    saveCompletedGauntletLevels(completedLevels, false);
                }

                appendCurrency(CCSprite::createWithSpriteFrameName("GDX_levelPoint.png"_spr), nullptr, levelPointsValue, rewardValue, false, ccColor3B{ 217, 40, 250 }, true);
            });
            co_return;
        }, []() {});
    }
};
