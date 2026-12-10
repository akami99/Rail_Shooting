#pragma once

#include "MathTypes.h"
#include "Sprite.h"
#include <algorithm>
#include <memory>

namespace AreneMikanEngine {

/// <summary>
/// 背景・赤残像・本体・枠の4枚スプライトで構成される汎用 HP ゲージウィジェット
/// </summary>
class HpGaugeWidget {
public:
    void Initialize(AreneMikanEngine::Vector2 frameScale = { 84.0f, 16.0f },
                    const AreneMikanEngine::Vector4& initialFillColor = { 1.0f, 0.85f, 0.1f, 1.0f }) {
        bgSprite_ = std::make_unique<Sprite>();
        bgSprite_->Initialize("white.png");
        bgSprite_->SetAnchorPoint({ 0.0f, 0.5f });
        bgSprite_->SetColor({ 0.08f, 0.08f, 0.08f, 0.85f });

        damageSprite_ = std::make_unique<Sprite>();
        damageSprite_->Initialize("white.png");
        damageSprite_->SetAnchorPoint({ 0.0f, 0.5f });
        damageSprite_->SetColor({ 1.0f, 0.2f, 0.1f, 0.9f });

        fillSprite_ = std::make_unique<Sprite>();
        fillSprite_->Initialize("white.png");
        fillSprite_->SetAnchorPoint({ 0.0f, 0.5f });
        fillSprite_->SetColor(initialFillColor);

        frameSprite_ = std::make_unique<Sprite>();
        frameSprite_->Initialize("ui/enemyHpFrame.png");
        frameSprite_->SetAnchorPoint({ 0.5f, 0.5f });
        frameSprite_->SetScale(frameScale);

        Reset();
    }

    void Reset() {
        damageBarRatio_ = 1.0f;
        isVisible_ = false;
    }

    void SetVisible(bool visible) { isVisible_ = visible; }
    bool IsVisible() const { return isVisible_; }

    void Update(AreneMikanEngine::Vector2 centerPos,
                float barWidth,
                float barHeight,
                AreneMikanEngine::Vector2 frameSize,
                float targetRatio,
                const AreneMikanEngine::Vector4& fillColor,
                float easingSpeed = 0.12f,
                float snapEpsilon = 0.005f) {
        const float clampedRatio = std::clamp(targetRatio, 0.0f, 1.0f);
        if (damageBarRatio_ > clampedRatio) {
            damageBarRatio_ -= (damageBarRatio_ - clampedRatio) * easingSpeed;
            if (damageBarRatio_ - clampedRatio < snapEpsilon) {
                damageBarRatio_ = clampedRatio;
            }
        } else {
            damageBarRatio_ = clampedRatio;
        }

        const float barLeftX = centerPos.x - barWidth * 0.5f;
        if (bgSprite_) {
            bgSprite_->SetTranslate({ barLeftX, centerPos.y });
            bgSprite_->SetScale({ barWidth, barHeight });
            bgSprite_->Update();
        }
        if (damageSprite_) {
            damageSprite_->SetTranslate({ barLeftX, centerPos.y });
            damageSprite_->SetScale({ barWidth * damageBarRatio_, barHeight });
            damageSprite_->Update();
        }
        if (fillSprite_) {
            fillSprite_->SetTranslate({ barLeftX, centerPos.y });
            fillSprite_->SetScale({ barWidth * clampedRatio, barHeight });
            fillSprite_->SetColor(fillColor);
            fillSprite_->Update();
        }
        if (frameSprite_) {
            frameSprite_->SetTranslate(centerPos);
            frameSprite_->SetScale(frameSize);
            frameSprite_->Update();
        }
        isVisible_ = true;
    }

    void UpdateStandard(AreneMikanEngine::Vector2 centerPos,
                        float barWidth,
                        float barHeight,
                        AreneMikanEngine::Vector2 frameSize,
                        float targetRatio,
                        float lowThreshold = 0.35f,
                        float easingSpeed = 0.12f,
                        float snapEpsilon = 0.005f) {
        const AreneMikanEngine::Vector4 fillColor = (targetRatio <= lowThreshold)
            ? AreneMikanEngine::Vector4{ 1.0f, 0.35f, 0.1f, 1.0f }
            : AreneMikanEngine::Vector4{ 1.0f, 0.85f, 0.1f, 1.0f };
        Update(centerPos, barWidth, barHeight, frameSize, targetRatio, fillColor, easingSpeed, snapEpsilon);
    }

    void Draw() const {
        if (!isVisible_) return;
        if (bgSprite_) bgSprite_->Draw();
        if (damageSprite_) damageSprite_->Draw();
        if (fillSprite_) fillSprite_->Draw();
        if (frameSprite_) frameSprite_->Draw();
    }

private:
    std::unique_ptr<Sprite> bgSprite_;
    std::unique_ptr<Sprite> damageSprite_;
    std::unique_ptr<Sprite> fillSprite_;
    std::unique_ptr<Sprite> frameSprite_;
    float damageBarRatio_ = 1.0f;
    bool isVisible_ = false;
};

} // namespace AreneMikanEngine
