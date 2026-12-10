#include "ShootingGameOverOverlay.h"
#include "ApplicationConfig.h"
#include "Config/JsonConfig.h"
#include "PostProcessManager.h"
#include "ShootingHUD.h"
#include "ShootingPlayerController.h"
#include "TextureManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#ifdef USE_IMGUI
#include "imgui.h"
#endif // USE_IMGUI

using namespace AreneMikanEngine;

bool ShootingGameOverOverlay::LoadLayoutConfig(const std::string& configPath) {
  nlohmann::json root;
  if (!JsonConfig::LoadFromFile(configPath, root)) {
    return false;
  }
  if (root.contains("gameOver") && root["gameOver"].is_object()) {
    const auto& g = root["gameOver"];
    retryPos_ = JsonConfig::ReadVec2(g, "retryPos", retryPos_);
    retryScale_ = JsonConfig::ReadVec2(g, "retryScale", retryScale_);
    titlePos_ = JsonConfig::ReadVec2(g, "titlePos", titlePos_);
    titleScale_ = JsonConfig::ReadVec2(g, "titleScale", titleScale_);
    deathReasonPos_ = JsonConfig::ReadVec2(g, "deathReasonPos", deathReasonPos_);
    deathReasonScale_ = JsonConfig::ReadVec2(g, "deathReasonScale", deathReasonScale_);
  }
  return true;
}

bool ShootingGameOverOverlay::SaveLayoutConfig(const std::string& configPath) const {
  nlohmann::json root;
  JsonConfig::LoadFromFile(configPath, root);
  root["gameOver"] = {
      { "retryPos", JsonConfig::ToJson(retryPos_) },
      { "retryScale", JsonConfig::ToJson(retryScale_) },
      { "titlePos", JsonConfig::ToJson(titlePos_) },
      { "titleScale", JsonConfig::ToJson(titleScale_) },
      { "deathReasonPos", JsonConfig::ToJson(deathReasonPos_) },
      { "deathReasonScale", JsonConfig::ToJson(deathReasonScale_) }
  };
  return JsonConfig::SaveToFile(configPath, root);
}

void ShootingGameOverOverlay::Initialize() {
  LoadLayoutConfig();
  constexpr std::array<const char*, 7> kGameOverTextures = {
      "gameover/selectRetry.png",
      "gameover/selectTitle.png",
      "gameover/NormalBullet.png",
      "gameover/EngineerRocket.png",
      "gameover/CoverBlast.png",
      "gameover/TimeUp.png",
      "gameover/DroneExplosion.png",
  };
  for (const char* texturePath : kGameOverTextures) {
    TextureManager::GetInstance()->LoadTexture(texturePath);
  }

  retrySprite_ = std::make_unique<Sprite>();
  retrySprite_->Initialize("gameover/selectRetry.png");
  retrySprite_->SetAnchorPoint({ 0.5f, 0.5f });
  retrySprite_->SetTranslate(retryPos_);
  retrySprite_->SetScale(retryScale_);
  retrySprite_->SetColor({ 1.0f, 1.0f, 1.0f, 0.4f });

  titleSprite_ = std::make_unique<Sprite>();
  titleSprite_->Initialize("gameover/selectTitle.png");
  titleSprite_->SetAnchorPoint({ 0.5f, 0.5f });
  titleSprite_->SetTranslate(titlePos_);
  titleSprite_->SetScale(titleScale_);
  titleSprite_->SetColor({ 1.0f, 1.0f, 1.0f, 0.4f });

  deathReasonSprite_ = std::make_unique<Sprite>();
  deathReasonSprite_->Initialize("gameover/NormalBullet.png");
  deathReasonSprite_->SetAnchorPoint({ 0.5f, 0.5f });
  deathReasonSprite_->SetTranslate(deathReasonPos_);
  deathReasonSprite_->SetScale(deathReasonScale_);
  deathReasonSprite_->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });

  selectedOption_ = SelectOption::kNone;
  transitionTimer_ = 0.0f;
}

void ShootingGameOverOverlay::Begin(DeathReason reason, float& outGameOverTimer) {
  struct DeathReasonTexture {
    DeathReason reason;
    const char* texturePath;
  };
  constexpr std::array<DeathReasonTexture, 5> kDeathReasonTextures = {{
    { DeathReason::kNormalBullet,   "gameover/NormalBullet.png" },
    { DeathReason::kEngineerRocket, "gameover/EngineerRocket.png" },
    { DeathReason::kCoverBlast,     "gameover/CoverBlast.png" },
    { DeathReason::kTimeUp,         "gameover/TimeUp.png" },
    { DeathReason::kDroneExplosion, "gameover/DroneExplosion.png" },
  }};

  std::string reasonTexturePath = "gameover/NormalBullet.png";
  for (const auto& entry : kDeathReasonTextures) {
    if (entry.reason == reason) {
      reasonTexturePath = entry.texturePath;
      break;
    }
  }

  if (deathReasonSprite_) {
    deathReasonSprite_->SetTexture(reasonTexturePath);
    deathReasonSprite_->SetTranslate(deathReasonPos_);
    deathReasonSprite_->SetScale(deathReasonScale_);
    deathReasonSprite_->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
    deathReasonSprite_->Update();
  }

  deathReason_ = reason;
  outGameOverTimer = 20.0f;
  selectedOption_ = SelectOption::kNone;
  transitionTimer_ = 0.0f;

  PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeVignette);
  PostProcessManager::GetInstance()->SetStrength(1.0f);
  PostProcessManager::GetInstance()->SetVignetteParams(16.0f, 0.8f);
}

ShootingGameOverOverlay::UpdateResult ShootingGameOverOverlay::Update(
    float phaseTimer, float& gameOverTimer, Vector2 mousePos, bool isClick,
    ShootingHUD* hud, ShootingPlayerController* playerController) {
  UpdateResult result;

  if (selectedOption_ == SelectOption::kNone) {
    gameOverTimer -= ApplicationConfig::kDeltaTime;
    if (gameOverTimer <= 0.0f) {
      gameOverTimer = 0.0f;
      selectedOption_ = SelectOption::kTitle;
      transitionTimer_ = 0.0f;
    }
  }

  float t = (std::min)(1.0f, phaseTimer / 1.0f);
  float vignetteScale = 16.0f;
  float vignetteExponent = 0.8f;
  if (selectedOption_ == SelectOption::kNone) {
    vignetteScale = 16.0f + (5.0f - 16.0f) * t;
    vignetteExponent = 0.8f + (1.5f - 0.8f) * t;
  } else {
    vignetteScale = 5.0f;
    vignetteExponent = 1.5f;
    if (transitionTimer_ >= kGameOverBlinkDuration) {
      float fadeT = (std::min)(1.0f, (transitionTimer_ - kGameOverBlinkDuration) / kGameOverFadeOutDuration);
      vignetteScale = 5.0f * (1.0f - fadeT);
      vignetteExponent = 1.5f + (6.0f - 1.5f) * fadeT;
    }
  }
  PostProcessManager::GetInstance()->SetVignetteParams(vignetteScale, vignetteExponent);

  if (retrySprite_ && titleSprite_) {
    retrySprite_->SetTranslate(retryPos_);
    retrySprite_->SetScale(retryScale_);
    titleSprite_->SetTranslate(titlePos_);
    titleSprite_->SetScale(titleScale_);

    if (selectedOption_ == SelectOption::kNone) {
      bool isHoverRetry = IsPointInRect(mousePos, retryPos_, retryScale_);
      bool isHoverTitle = IsPointInRect(mousePos, titlePos_, titleScale_);

      retrySprite_->SetColor({ 1.0f, 1.0f, 1.0f, isHoverRetry ? 1.0f : 0.4f });
      titleSprite_->SetColor({ 1.0f, 1.0f, 1.0f, isHoverTitle ? 1.0f : 0.4f });

      result.updateCrosshair = true;
      result.hoverAny = (isHoverRetry || isHoverTitle);

      if (isClick) {
        if (isHoverRetry) {
          selectedOption_ = SelectOption::kRetry;
          transitionTimer_ = 0.0f;
        } else if (isHoverTitle) {
          selectedOption_ = SelectOption::kTitle;
          transitionTimer_ = 0.0f;
        }
      }
    } else {
      transitionTimer_ += ApplicationConfig::kDeltaTime;

      if (transitionTimer_ < kGameOverBlinkDuration) {
        bool isBlinkOn = std::sin(transitionTimer_ * 30.0f) > 0.0f;
        float blinkAlpha = isBlinkOn ? 1.0f : 0.0f;

        if (selectedOption_ == SelectOption::kRetry) {
          retrySprite_->SetColor({ 1.0f, 1.0f, 1.0f, blinkAlpha });
          titleSprite_->SetColor({ 1.0f, 1.0f, 1.0f, 0.1f });
        } else {
          titleSprite_->SetColor({ 1.0f, 1.0f, 1.0f, blinkAlpha });
          retrySprite_->SetColor({ 1.0f, 1.0f, 1.0f, 0.1f });
        }
      } else {
        float fadeElapsed = transitionTimer_ - kGameOverBlinkDuration;
        float fadeT = (std::min)(1.0f, fadeElapsed / kGameOverFadeOutDuration);
        float remainAlpha = 1.0f - fadeT;

        if (hud) {
          hud->ApplyGameOverFade(remainAlpha);
        }
        if (deathReasonSprite_) {
          deathReasonSprite_->SetColor({ 1.0f, 1.0f, 1.0f, remainAlpha });
        }
        if (selectedOption_ == SelectOption::kRetry) {
          retrySprite_->SetColor({ 1.0f, 1.0f, 1.0f, remainAlpha });
          titleSprite_->SetColor({ 1.0f, 1.0f, 1.0f, 0.0f });
        } else {
          titleSprite_->SetColor({ 1.0f, 1.0f, 1.0f, remainAlpha });
          retrySprite_->SetColor({ 1.0f, 1.0f, 1.0f, 0.0f });
        }
        if (playerController) {
          playerController->FadeCrosshair(remainAlpha);
        }

        if (fadeElapsed >= (kGameOverFadeOutDuration + kGameOverWaitAfterFade)) {
          if (selectedOption_ == SelectOption::kRetry) {
            result.requestRetry = true;
          } else {
            result.requestTitle = true;
          }
          return result;
        }
      }
    }

    retrySprite_->Update();
    titleSprite_->Update();
    if (deathReasonSprite_) {
      deathReasonSprite_->Update();
    }
  }

  return result;
}

void ShootingGameOverOverlay::Draw() {
  if (retrySprite_) {
    retrySprite_->Draw();
  }
  if (titleSprite_) {
    titleSprite_->Draw();
  }
  if (deathReasonSprite_) {
    deathReasonSprite_->Draw();
  }
}

bool ShootingGameOverOverlay::IsPointInRect(Vector2 point, Vector2 center, Vector2 size) {
  float halfW = size.x * 0.5f;
  float halfH = size.y * 0.5f;
  return (point.x >= center.x - halfW && point.x <= center.x + halfW &&
          point.y >= center.y - halfH && point.y <= center.y + halfH);
}

#ifdef USE_IMGUI
void ShootingGameOverOverlay::UpdateImGui() {
  if (ImGui::TreeNode("Retry/Title Select UI")) {
    ImGui::DragFloat2("Retry Pos", &retryPos_.x, 1.0f);
    ImGui::DragFloat2("Retry Scale", &retryScale_.x, 1.0f);
    ImGui::Separator();
    ImGui::DragFloat2("Title Pos", &titlePos_.x, 1.0f);
    ImGui::DragFloat2("Title Scale", &titleScale_.x, 1.0f);
    ImGui::TreePop();
  }

  if (ImGui::TreeNode("GameOver Death Reason UI")) {
    bool changed = false;
    changed |= ImGui::DragFloat2("Pos##DeathReason", &deathReasonPos_.x, 1.0f);
    changed |= ImGui::DragFloat2("Scale##DeathReason", &deathReasonScale_.x, 1.0f);
    if (changed && deathReasonSprite_) {
      deathReasonSprite_->SetTranslate(deathReasonPos_);
      deathReasonSprite_->SetScale(deathReasonScale_);
    }
    ImGui::TreePop();
  }
}
#endif // USE_IMGUI
