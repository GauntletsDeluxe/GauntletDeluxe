#include <Geode/Geode.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/utils/web.hpp>
#include <dankmeme.argon/argon.hpp>
#include <arc/runtime/Runtime.hpp>
#include "../include/GDXConstant.hpp"
#include "../include/GDXAntiCheat.hpp"
#include <arcticwoof.currency-reward-api/API.hpp>

using namespace geode::prelude;
using namespace gdx;
using namespace arcticwoof;

using CompletionStats = GDXAntiCheat::Stats;

class $modify(GDXPlayLayer, PlayLayer) {
    struct Fields {
        async::TaskHolder<> m_requestTask;
        bool m_submitted = false;
        bool m_hasPendingReward = false;
        int m_pendingReward = 0;
        int m_pendingLevelPoints = 0;
        int m_pendingLevelId = 0;
        int m_pollTicks = 0;
        bool m_antiCheatEnabled = false;
        bool m_fastLayoutsAntiCheatEnabled = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        int levelId = level ? static_cast<int>(level->m_levelID) : 0;
        bool useAntiCheat = levelId && gdx::isPlayingGauntletLevel(levelId) && !gdx::isLocalPlayingGauntletLevel(levelId);
        bool fastLayoutsEnabled = useAntiCheat && GDXAntiCheat::enableFastLayoutsAntiCheat();

        if (!PlayLayer::init(level, dontCreateObjects)) {
            if (fastLayoutsEnabled) GDXAntiCheat::disableFastLayoutsAntiCheat();
            return false;
        }

        m_fields->m_fastLayoutsAntiCheatEnabled = fastLayoutsEnabled;
        if (useAntiCheat) {
            GDXAntiCheat::enableQOLModAntiCheat();
            m_fields->m_antiCheatEnabled = true;
        }
        return true;
    }

    void onQuit() {
        if (m_fields->m_antiCheatEnabled) {
            GDXAntiCheat::disableQOLModAntiCheat();
            m_fields->m_antiCheatEnabled = false;
        }
        if (m_fields->m_fastLayoutsAntiCheatEnabled) {
            GDXAntiCheat::disableFastLayoutsAntiCheat();
            m_fields->m_fastLayoutsAntiCheatEnabled = false;
        }
        PlayLayer::onQuit();
    }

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
        bool flagged = GDXAntiCheat::isCheating(stats);
        auto flagReason = GDXAntiCheat::getFlagReason(stats);
        if (flagged) {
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
        body["flagged"] = flagged;
        body["flagReason"] = flagReason;
        body["levelLength"] = stats.levelLength;
        body["levelTotalAttempts"] = stats.totalAttempts;
        body["levelTotalJumps"] = stats.totalJumps;
        body["levelEndX"] = static_cast<int>(stats.endXPosition);

        auto self = gdx::mainThreadWeakRef<PlayLayer>(this);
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
                auto playLayer = self->lock();
                if (!playLayer) return;

                auto completedLevels = loadCompletedGauntletLevels(false);
                if (!completedLevels.contains(levelId)) {
                    completedLevels.insert(levelId);
                    saveCompletedGauntletLevels(completedLevels, false);
                }
                auto pointCurrency = CurrencyQueue::createWithSprite(CCSprite::createWithSpriteFrameName("GDX_levelPoint.png"_spr), "level-points"_spr, true);
                if (!pointCurrency) return;
                // the server total already includes the reward, so count up from the previous total
                pointCurrency->setValue(static_cast<int>(levelPointsValue - rewardValue));
                pointCurrency->setCount(static_cast<int>(rewardValue));
                pointCurrency->setColor({ 217, 40, 250 });
            });
            co_return;
        }, []() {});
    }
};
