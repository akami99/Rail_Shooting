#pragma once
#include "MathTypes.h"
#include "Sprite.h"
#include <memory>
#include <string>

class ShootingHUD;
class ShootingPlayerController;

/// <summary>
/// シューティングシーンのゲームオーバー画面（敗北要因・RETRY/TITLE 選択・暗転遷移）を管理するクラス
/// </summary>
class ShootingGameOverOverlay {
public:
    enum class DeathReason {
        kNormalBullet,
        kEngineerRocket,
        kCoverBlast,
        kTimeUp,
        kDroneExplosion
    };

    enum class SelectOption {
        kNone,
        kRetry,
        kTitle
    };

    struct UpdateResult {
        bool hoverAny = false;
        bool updateCrosshair = false;
        bool requestRetry = false;
        bool requestTitle = false;
    };

    ShootingGameOverOverlay() = default;
    ~ShootingGameOverOverlay() = default;

    void Initialize();
    bool LoadLayoutConfig(const std::string& configPath = "Resources/Configs/ui_layout.json");
    bool SaveLayoutConfig(const std::string& configPath = "Resources/Configs/ui_layout.json") const;
    void Begin(DeathReason reason, float& outGameOverTimer);
    UpdateResult Update(float phaseTimer, float& gameOverTimer, AreneMikanEngine::Vector2 mousePos, bool isClick,
                        ShootingHUD* hud, ShootingPlayerController* playerController);
    void Draw();

    const AreneMikanEngine::Vector2& GetRetryPos() const { return retryPos_; }
    const AreneMikanEngine::Vector2& GetTitlePos() const { return titlePos_; }

#ifdef USE_IMGUI
    void UpdateImGui();
#endif // USE_IMGUI

private:
    static bool IsPointInRect(AreneMikanEngine::Vector2 point, AreneMikanEngine::Vector2 center, AreneMikanEngine::Vector2 size);

    static constexpr float kGameOverBlinkDuration = 0.6f;
    static constexpr float kGameOverFadeOutDuration = 0.8f;
    static constexpr float kGameOverWaitAfterFade = 0.5f;

    DeathReason deathReason_ = DeathReason::kNormalBullet;
    SelectOption selectedOption_ = SelectOption::kNone;
    float transitionTimer_ = 0.0f;

    std::unique_ptr<AreneMikanEngine::Sprite> retrySprite_;
    std::unique_ptr<AreneMikanEngine::Sprite> titleSprite_;
    AreneMikanEngine::Vector2 retryPos_ = { 300.0f, 360.0f };
    AreneMikanEngine::Vector2 retryScale_ = { 300.0f, 150.0f };
    AreneMikanEngine::Vector2 titlePos_ = { 980.0f, 360.0f };
    AreneMikanEngine::Vector2 titleScale_ = { 300.0f, 150.0f };

    std::unique_ptr<AreneMikanEngine::Sprite> deathReasonSprite_;
    AreneMikanEngine::Vector2 deathReasonPos_ = { 640.0f, 140.0f };
    AreneMikanEngine::Vector2 deathReasonScale_ = { 512.0f, 64.0f };
};
