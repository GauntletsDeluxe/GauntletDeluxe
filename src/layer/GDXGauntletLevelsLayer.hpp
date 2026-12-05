#include <Geode/Geode.hpp>
#include <vector>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Toggler.hpp>

using namespace geode::prelude;

struct GDXGauntletLevelEntry {
    int levelId = 0;
    std::string levelName;
    std::string creatorName;
    std::string songName;
    int songId = 0;
    int reward = 0;
};

class GDXGauntletLevelsLayer : public CCLayer {
public:
    static GDXGauntletLevelsLayer* create(CCArray* levels, const std::string& title, const cocos2d::ccColor3B& color, int gauntletIndex, const matjson::Value& gauntletData, bool localMode = false);

private:
    bool init(CCArray* levels, const std::string& title, const cocos2d::ccColor3B& color, int gauntletIndex, const matjson::Value& gauntletData, bool localMode);
    void onEnter() override;
    void onEnterTransitionDidFinish() override;
    void keyBackClicked() override;
    void update(float dt) override;
    void onLevelClicked(CCObject* sender);
    void onGauntletInfo(CCObject* sender);
    void onLikeItem(CCObject* sender);
    void onSafeItem(CCObject* sender);
    void onFavoriteItem(CCObject* sender);
    int gauntletId() const;
    void onExportGauntlet(CCObject* sender);
    void refreshCompletionIcons();

    std::vector<GDXGauntletLevelEntry> m_levels;
    std::string m_gauntletTitle;
    cocos2d::ccColor3B m_backgroundColor;
    int m_gauntletIndex = -1;
    matjson::Value m_gauntletData;

    CCMenu* m_levelsMenu = nullptr;
    Toggler* m_favoriteBtn = nullptr;
    Button* m_feedbackBtn = nullptr;
    Button* m_safeBtn = nullptr;
    bool m_gauntletCompleted = false;
    LoadingSpinner* m_pendingSpinner = nullptr;
    std::string m_pendingKey;
    int m_pendingLevelId = -1;
    float m_pendingTimeout = 0.0f;
    bool m_localMode = false;
};