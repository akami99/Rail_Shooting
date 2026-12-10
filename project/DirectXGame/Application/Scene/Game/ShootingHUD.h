#pragma once
#include "MathTypes.h"
#include "Sprite.h"
#include <memory>
#include <vector>

/// <summary>
/// シューティングシーンのHUD（ライフ・スコア・タイマー・プログレスバー・案内UI・Ready/Go演出・カバー演出）を管理するクラス
/// </summary>
class ShootingHUD {
public:
    ShootingHUD() = default;
    ~ShootingHUD() = default;

    static constexpr float kReadyGoTotalDuration = 2.4f;

    void Initialize(const std::vector<float>& sectionProgresses, float maxProgress, int lifeSegments, float initialGameTimer);
    bool LoadLayoutConfig(const std::string& configPath = "Resources/Configs/ui_layout.json");
    bool SaveLayoutConfig(const std::string& configPath = "Resources/Configs/ui_layout.json") const;

    // 各状態での更新
    void UpdateReadyGo(float phaseTimer);
    void HideReadyGo();

    void UpdateLifeGauge(int playerHp, int maxPlayerHp, float lifeBlinkTimer);
    void ResetLifeGauge(int playerHp, int maxPlayerHp);

    void UpdateScoreAndGuides(int score, bool isCovering);
    void UpdateProgressBar(AreneMikanEngine::Vector2 basePos, AreneMikanEngine::Vector2 baseSize,
                           float progress, float maxProgress,
                           const std::vector<float>& sectionProgresses,
                           const std::vector<bool>& sectionCleared,
                           bool isSwarmBattle, bool isMovementPaused, float lifeBlinkTimer);
    void UpdateGameplayProgressBar(float progress, float maxProgress,
                                   const std::vector<float>& sectionProgresses,
                                   const std::vector<bool>& sectionCleared,
                                   bool isSwarmBattle, bool isMovementPaused, float lifeBlinkTimer);
    void UpdateGameOverProgressBar(float progress, float maxProgress,
                                   const std::vector<float>& sectionProgresses,
                                   const std::vector<bool>& sectionCleared,
                                   float lifeBlinkTimer);

    void UpdateGameplayTimer(float gameTimer);
    void UpdateGameOverTimer(float gameOverTimer);
    void ApplyGameOverFade(float remainAlpha);
    void ResetGameOverColors();
    void SetShowProgressIcons(bool show) { showProgressIcons_ = show; }
    void SetShowEscAndRSprites(bool show) { showEscAndRSprites_ = show; }
    void SetShowControlSprite(bool show) { showControlSprite_ = show; }
    void ApplyUiAlpha(float alpha);

    // 描画
    void DrawCover(bool isCovering);
    void DrawGameplayBackgrounds();
    void DrawGameOverBackgrounds();
    void DrawLifeGauge(int playerHp, int maxPlayerHp);
    void DrawProgressBar();
    void DrawScoreAndGuides();
    void DrawTimer(bool showDecimals);
    void DrawReadyGo();

#ifdef USE_IMGUI
    void UpdateGuidesImGui();
    bool UpdateReadyGoImGui();
    void UpdateProgressBarImGui();
    void UpdateTimerImGui(float& gameOverTimer);
#endif

private:
    void UpdateTimerInternal(float timeValue, AreneMikanEngine::Vector2 basePos, AreneMikanEngine::Vector2 bgSize,
                             AreneMikanEngine::Vector2 digitSize, float spacing, AreneMikanEngine::Vector2 dotSize, bool showDecimals);

private:
    int lifeSegments_ = 3;

    // ライフUI
    std::unique_ptr<AreneMikanEngine::Sprite> lifeBg_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> lifeUnits_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> lifeDividers_;

    // プログレスバーUI
    std::unique_ptr<AreneMikanEngine::Sprite> progressBg_;
    std::unique_ptr<AreneMikanEngine::Sprite> progressBar_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> waveTickSprites_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> waveIconSprites_;
    std::unique_ptr<AreneMikanEngine::Sprite> bossWaveIconSprite_;
    std::unique_ptr<AreneMikanEngine::Sprite> playerMarkerSprite_;

    AreneMikanEngine::Vector2 progressPos_ = { 480.0f, 48.0f };
    AreneMikanEngine::Vector2 progressSize_ = { 300.0f, 16.0f };
    float bossIconScale_ = 24.0f;
    float bossIconSpacing_ = 6.0f;
    AreneMikanEngine::Vector2 gameOverProgressPos_ = { 440.0f, 620.0f };
    AreneMikanEngine::Vector2 gameOverProgressSize_ = { 400.0f, 18.0f };

    // スコア・タイマーUI
    std::unique_ptr<AreneMikanEngine::Sprite> scoreBg_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> scoreUnits_;
    std::unique_ptr<AreneMikanEngine::Sprite> timerBg_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> timerUnits_;
    std::unique_ptr<AreneMikanEngine::Sprite> timerDot_;

    AreneMikanEngine::Vector2 timerPos_ = { 550.0f, 70.0f };
    AreneMikanEngine::Vector2 timerBgSize_ = { 160.0f, 42.0f };
    AreneMikanEngine::Vector2 timerDigitSize_ = { 20.0f, 32.0f };
    float timerDigitSpacing_ = 30.0f;
    AreneMikanEngine::Vector2 timerDotSize_ = { 4.0f, 4.0f };

    AreneMikanEngine::Vector2 gameOverTimerPos_ = { 540.0f, 310.0f };
    AreneMikanEngine::Vector2 gameOverTimerBgSize_ = { 200.0f, 100.0f };
    AreneMikanEngine::Vector2 gameOverTimerDigitSize_ = { 52.0f, 76.0f };
    float gameOverTimerDigitSpacing_ = 60.0f;
    AreneMikanEngine::Vector2 gameOverTimerDotSize_ = { 6.0f, 6.0f };

    // ESC / R / 操作説明スプライト
    std::unique_ptr<AreneMikanEngine::Sprite> escTextSprite_;
    AreneMikanEngine::Vector2 escTextPos_ = { 30.0f, 85.0f };
    AreneMikanEngine::Vector2 escTextScale_ = { 160.0f, 40.0f };

    std::unique_ptr<AreneMikanEngine::Sprite> rTextSprite_;
    AreneMikanEngine::Vector2 rTextPos_ = { 30.0f, 130.0f };
    AreneMikanEngine::Vector2 rTextScale_ = { 160.0f, 40.0f };

    std::unique_ptr<AreneMikanEngine::Sprite> controlSprite_;
    AreneMikanEngine::Vector2 controlPos_ = { 1120.0f, 620.0f };
    AreneMikanEngine::Vector2 controlScale_ = { 256.0f, 128.0f };

    // Ready / Go 帯リール演出
    std::unique_ptr<AreneMikanEngine::Sprite> readyGoRibbon_;
    std::unique_ptr<AreneMikanEngine::Sprite> readyTextSprite_;
    std::unique_ptr<AreneMikanEngine::Sprite> goTextSprite_;
    AreneMikanEngine::Vector2 readyGoRibbonSize_ = { 1280.0f, 130.0f };
    AreneMikanEngine::Vector2 readyTextScale_ = { 320.0f, 160.0f };
    AreneMikanEngine::Vector2 goTextScale_ = { 320.0f, 160.0f };
    float readyGoRibbonY_ = 360.0f;
    bool isRibbonVisible_ = false;
    bool isReadyVisible_ = false;
    bool isGoVisible_ = false;

    // カバー演出UI
    std::unique_ptr<AreneMikanEngine::Sprite> coverOverlay_;
    bool showProgressIcons_ = true;
    bool showEscAndRSprites_ = true;
    bool showControlSprite_ = true;
};
