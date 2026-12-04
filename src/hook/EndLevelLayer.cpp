#include <Geode/Geode.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include "../include/GDXConstant.hpp"

using namespace geode::prelude;
using namespace gdx;

class $modify(GDXEndLevelLayer, EndLevelLayer) {
    void customSetup() override {
        EndLevelLayer::customSetup();
        if (m_playLayer->m_isPracticeMode) return;
        if (!m_playLayer->m_level) return;

        int playedLevelId = static_cast<int>(m_playLayer->m_level->m_levelID);
        if (!gdx::isLocalPlayingGauntletLevel(playedLevelId)) return;

        if (m_playLayer->m_level->m_normalPercent >= 100) {
            log::debug("local gauntlet level {} completed", m_playLayer->m_level->m_levelID);
            if (this->m_listLayer) {
                int levelId = static_cast<int>(this->m_playLayer->m_level->m_levelID);
                auto completedLevels = loadCompletedGauntletLevels(true);
                if (!completedLevels.contains(levelId)) {
                    completedLevels.insert(levelId);
                    saveCompletedGauntletLevels(completedLevels, true);

                    auto completedIcon = CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
                    if (completedIcon) {
                        completedIcon->setPosition({55.f, this->m_listLayer->getContentSize().height / 2.f});
                        completedIcon->setScale(1.4f);
                        completedIcon->setOpacity(0);
                        this->m_listLayer->addChild(completedIcon, 3);

                        auto scaleAction = CCScaleBy::create(.6f, .8f);
                        auto bounceAction = CCEaseBounceOut::create(scaleAction);
                        auto fadeAction = CCFadeIn::create(0.6f);
                        auto spawnAction = CCSpawn::createWithTwoActions(bounceAction, fadeAction);
                        completedIcon->runAction(spawnAction);
                    }

                    Notification::create("Local gauntlet level completed!", NotificationIcon::Success)->show();
                    // @geode-ignore(unknown-resource)
                    FMODAudioEngine::sharedEngine()->playEffect("gold02.ogg");
                    auto circleWave = CCCircleWave::create(10.f, 110.f, 0.5f, false);
                    circleWave->setPosition({55.f, this->m_listLayer->getContentSize().height / 2.f});
                    circleWave->m_color = ccColor3B({110, 210, 40});
                    this->m_listLayer->addChild(circleWave, 3);
                }
            }
        }
        gdx::setLocalPlayingGauntletLevel(false);
    }
};
