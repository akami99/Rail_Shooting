#include "TitleScene.h"
#include "ApplicationConfig.h" // kDeltaTimeなど
#include "GameSession.h"
#include "BlendMode.h"
#include "DX12Context.h"
#include "ImGuiManager.h"
#include "Input.h"
#include "LightManager.h"
#include "Model.h"
#include "ModelManager.h"
#include "Object3dCommon.h"
#include "ParticleManager.h"
#include "PostProcessManager.h"
#include "SceneManager.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "Win32Window.h"
// 計算用関数など
#include "MathUtils.h"
#include "MatrixGenerators.h"

// using
using namespace MathUtils;
using namespace MathGenerators;
using namespace BlendMode;

namespace {
Vector2 WorldToScreen(const Vector3& worldPos, Camera* camera) {
  if (!camera) return { 640.0f, 360.0f };
  const Matrix4x4& matViewProj = camera->GetViewProjectionMatrix();
  float x = worldPos.x * matViewProj.m[0][0] + worldPos.y * matViewProj.m[1][0] + worldPos.z * matViewProj.m[2][0] + matViewProj.m[3][0];
  float y = worldPos.x * matViewProj.m[0][1] + worldPos.y * matViewProj.m[1][1] + worldPos.z * matViewProj.m[2][1] + matViewProj.m[3][1];
  float w = worldPos.x * matViewProj.m[0][3] + worldPos.y * matViewProj.m[1][3] + worldPos.z * matViewProj.m[2][3] + matViewProj.m[3][3];
  if (std::abs(w) > 0.0001f) {
    x /= w;
    y /= w;
  }
  float screenX = (x + 1.0f) * 0.5f * static_cast<float>(Win32Window::kClientWidth);
  float screenY = (1.0f - y) * 0.5f * static_cast<float>(Win32Window::kClientHeight);
  return { screenX, screenY };
}
} // namespace

// =========================================================================
// 的の状態 (TargetState) State Pattern 実装
// =========================================================================
class TitleScene::StandingTargetState final : public TitleScene::ITargetState {
public:
  void OnEnter(TargetBoardInfo& target) override {
    target.fallAngle_ = 0.0f;
  }

  void Update(TargetBoardInfo& target, float deltaTime) override {
    if (target.isMoving_ && target.object_) {
      target.moveTimer_ += deltaTime;
      Vector3 pos = target.basePosition_;
      pos.x += std::sin(target.moveTimer_ * target.moveSpeed_) * target.moveAmplitude_;
      target.object_->SetTranslate(pos);
    }
    target.fallAngle_ = 0.0f;
  }

  bool CanBeShot() const override { return true; }

  void OnShot(TargetBoardInfo& target) override;
};

class TitleScene::FallingTargetState final : public TitleScene::ITargetState {
public:
  void Update(TargetBoardInfo& target, float deltaTime) override;
};

class TitleScene::DownTargetState final : public TitleScene::ITargetState {
public:
  void OnEnter(TargetBoardInfo& target) override {
    target.downTimer_ = 0.0f;
  }

  void Update(TargetBoardInfo& target, float deltaTime) override;
};

class TitleScene::RisingTargetState final : public TitleScene::ITargetState {
public:
  void Update(TargetBoardInfo& target, float deltaTime) override {
    target.fallAngle_ -= kTargetRiseSpeed * deltaTime;
    if (target.fallAngle_ <= 0.0f) {
      target.fallAngle_ = 0.0f;
      target.ChangeState(std::make_unique<StandingTargetState>());
    }
  }
};

void TitleScene::StandingTargetState::OnShot(TargetBoardInfo& target) {
  target.ChangeState(std::make_unique<FallingTargetState>());
}

void TitleScene::FallingTargetState::Update(TargetBoardInfo& target, float deltaTime) {
  const float maxAngle = std::numbers::pi_v<float> * 0.5f;
  target.fallAngle_ += kTargetFallSpeed * deltaTime;
  if (target.fallAngle_ >= maxAngle) {
    target.fallAngle_ = maxAngle;
    target.ChangeState(std::make_unique<DownTargetState>());
  }
}

void TitleScene::DownTargetState::Update(TargetBoardInfo& target, float deltaTime) {
  if (target.preventAutoRise_) {
    return;
  }
  target.downTimer_ += deltaTime;
  if (target.downTimer_ >= kTargetWaitDuration) {
    target.ChangeState(std::make_unique<RisingTargetState>());
  }
}

// =========================================================================
// シーン進行フェーズ (Phase) State Pattern 実装
// =========================================================================
class TitleScene::IntroBlinkPhaseState final : public TitleScene::ITitlePhaseState {
public:
  void Update(TitleScene& scene) override {
    scene.UpdateIntroBlink();
    scene.UpdateCrosshairAndRaycast();
  }
};

class TitleScene::MainPhaseState final : public TitleScene::ITitlePhaseState {
public:
  void Update(TitleScene& scene) override {
    POINT curMouse;
    GetCursorPos(&curMouse);
    ScreenToClient(Win32Window::GetInstance()->GetHwnd(), &curMouse);
    Vector2 currentMousePos = { static_cast<float>(curMouse.x), static_cast<float>(curMouse.y) };

    bool hasUserInput = false;
    if (Length(Vector3{ currentMousePos.x - scene.lastRecordedMousePos_.x,
                        currentMousePos.y - scene.lastRecordedMousePos_.y, 0.0f }) > 2.0f) {
      hasUserInput = true;
    }
    scene.lastRecordedMousePos_ = currentMousePos;
    if (Input::GetInstance()->IsMouseButtonTriggered(0) || Input::GetInstance()->IsMouseButtonTriggered(1)) {
      hasUserInput = true;
    }
    for (int k = 0; k < 256; ++k) {
      if (Input::GetInstance()->IsKeyDown(k)) {
        hasUserInput = true;
        break;
      }
    }

    if (hasUserInput) {
      scene.idleTimer_ = 0.0f;
      if (scene.isStartingDemo_) {
        scene.isStartingDemo_ = false;
        GameSession::GetInstance().SetDemoMode(false);
      }
    } else {
      scene.idleTimer_ += ApplicationConfig::kDeltaTime;
    }

    // 一定時間無入力でデモシーケンス開始
    if (scene.idleTimer_ >= kDemoIdleTimeout && !scene.isStartingDemo_) {
      scene.isStartingDemo_ = true;
      scene.demoCursorPos_ = currentMousePos;
      GameSession::GetInstance().SetDemoMode(true);
    }

    // デモ開始時：スタート看板へ自動エイム＆自動射撃
    if (scene.isStartingDemo_) {
      Vector3 boardWorldPos = scene.startBoardObjectSettings_.position_;
      boardWorldPos.y += 0.3f;
      Vector2 boardScreenPos = WorldToScreen(boardWorldPos, scene.camera_.get());

      scene.demoCursorPos_.x += (boardScreenPos.x - scene.demoCursorPos_.x) * 0.10f;
      scene.demoCursorPos_.y += (boardScreenPos.y - scene.demoCursorPos_.y) * 0.10f;

      float distToBoard = Length(Vector3{ scene.demoCursorPos_.x - boardScreenPos.x,
                                          scene.demoCursorPos_.y - boardScreenPos.y, 0.0f });
      if (distToBoard < 30.0f) {
        if (scene.startBoardObjectSettings_.state_ == StartBoardState::Standing) {
          scene.startBoardObjectSettings_.state_ = StartBoardState::Falling;
        }
      }
    }

    scene.UpdateCrosshairAndRaycast();
    scene.UpdateEnemyShooting();
    scene.UpdateProjectiles();
    scene.UpdateCover();
    scene.UpdatePlayerShot();
    scene.UpdateTargetsAnimation();
    scene.UpdateStartBoardAnimation(true);
    scene.UpdateTutorialBoardAnimation();
  }
};

class TitleScene::EnteringTutorialPhaseState final : public TitleScene::ITitlePhaseState {
public:
  void OnEnter(TitleScene& scene) override;
  void Update(TitleScene& scene) override;
};

class TitleScene::TutorialPhaseState final : public TitleScene::ITitlePhaseState {
public:
  void Update(TitleScene& scene) override;
};

class TitleScene::ExitingTutorialPhaseState final : public TitleScene::ITitlePhaseState {
public:
  void OnEnter(TitleScene& scene) override;
  void Update(TitleScene& scene) override;
};

void TitleScene::EnteringTutorialPhaseState::OnEnter(TitleScene& scene) {
  scene.tutorialTransitionTimer_ = 0.0f;
  scene.isTutorialUiActive_ = true;
  scene.showTutorialStepControl_ = false;
  scene.showTutorialText_ = false;
  scene.tutorialControlAlpha_ = 0.0f;
  scene.titleUiAlpha_ = 1.0f;
  scene.tutorialUiAlpha_ = 0.0f;
  if (scene.tutorialHud_) {
    scene.tutorialHud_->SetShowControlSprite(false);
  }
  scene.isStartingDemo_ = false;
  GameSession::GetInstance().SetDemoMode(false);
  scene.projectiles_.clear();
  scene.isAutoCovering_ = false;
  scene.isCovering_ = false;

  // スタート看板が立っていれば倒す
  if (scene.startBoardObjectSettings_.state_ == StartBoardState::Standing) {
    scene.startBoardObjectSettings_.state_ = StartBoardState::Falling;
  }

  auto ctx = scene.BuildTutorialContext();
  if (scene.tutorialController_) {
    scene.tutorialController_->Start(ctx);
  }
  if (scene.tutorialHud_) {
    const int maxHp = scene.tutorialPlayerController_ ? scene.tutorialPlayerController_->GetMaxHp() : ShootingPlayerController::kMaxHp;
    scene.tutorialHud_->ResetLifeGauge(maxHp, maxHp);
  }
}

void TitleScene::EnteringTutorialPhaseState::Update(TitleScene& scene) {
  scene.tutorialTransitionTimer_ += ApplicationConfig::kDeltaTime;
  float t = std::clamp(scene.tutorialTransitionTimer_ / kTutorialFadeDuration, 0.0f, 1.0f);
  scene.titleUiAlpha_ = 1.0f - t;
  scene.tutorialUiAlpha_ = t;

  if (scene.titleTextSprite_) {
    scene.titleTextSprite_->SetColor({ 1.0f, 1.0f, 1.0f, scene.titleUiAlpha_ });
  }
  if (scene.controlSprite_) {
    scene.controlSprite_->SetColor({ 1.0f, 1.0f, 1.0f, scene.titleUiAlpha_ });
  }

  scene.UpdateStartBoardAnimation(false);
  scene.UpdateTutorialBoardAnimation();
  scene.UpdateTargetsAnimation();
  scene.UpdateCrosshairAndRaycast();

  // HUD / プレイヤーUIのフェードイン更新
  if (scene.tutorialPlayerController_) {
    scene.tutorialPlayerController_->UpdateCrosshair(scene.currentMousePos_, scene.currentAimTarget_ == TargetType::TargetBoard);
    scene.tutorialPlayerController_->UpdateUI(*scene.camera_, static_cast<float>(Win32Window::kClientWidth), static_cast<float>(Win32Window::kClientHeight));
    scene.tutorialPlayerController_->ApplyUiAlpha(scene.tutorialUiAlpha_);
  }
  if (scene.tutorialHud_ && scene.tutorialController_) {
    std::vector<float> stepProgresses = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f };
    std::vector<bool> stepCleared(7, false);
    const int maxHp = scene.tutorialPlayerController_ ? scene.tutorialPlayerController_->GetMaxHp() : ShootingPlayerController::kMaxHp;
    scene.tutorialHud_->UpdateLifeGauge(maxHp, maxHp, 0.0f);
    scene.tutorialHud_->UpdateScoreAndGuides(0, false);
    scene.tutorialHud_->UpdateGameplayProgressBar(0.0f, static_cast<float>(TutorialController::kTotalSteps), stepProgresses, stepCleared, false, false, 0.0f);
    scene.tutorialHud_->UpdateGameplayTimer(0.0f);
    scene.tutorialHud_->ApplyUiAlpha(scene.tutorialUiAlpha_);
  }

  if (scene.tutorialTransitionTimer_ >= kTutorialFadeDuration) {
    scene.titleUiAlpha_ = 0.0f;
    scene.tutorialUiAlpha_ = 1.0f;
    scene.ChangePhaseState(std::make_unique<TutorialPhaseState>());
  }
}

void TitleScene::TutorialPhaseState::Update(TitleScene& scene) {
  scene.tutorialLifeBlinkTimer_ += ApplicationConfig::kDeltaTime;

  if (scene.tutorialPlayerController_) {
    scene.tutorialPlayerController_->UpdateCoverAndWeapon(false, false, scene.camera_.get(), scene.tutorialEffectManager_.get());
    scene.coverYOffset_ = scene.tutorialPlayerController_->GetCoverYOffset();
    scene.isCovering_ = scene.tutorialPlayerController_->IsCovering();
    Vector3 camPos = scene.cameraSettings_.translate;
    camPos.y += scene.coverYOffset_;
    scene.camera_->SetTranslate(camPos);
  }

  scene.UpdateStartBoardAnimation(false);
  scene.UpdateTutorialBoardAnimation();
  scene.UpdateCrosshairAndRaycast();

  auto ctx = scene.BuildTutorialContext();

  if (scene.tutorialPlayerController_ && scene.tutorialPlayerController_->TryFire(false, false)) {
    // アモUI消費エフェクト（残り弾薬UIの右端付近を逆投影して発生）
    if (scene.tutorialEffectManager_ && scene.camera_) {
      const float sparkScreenX = 208.0f;
      const float sparkScreenY = 646.0f;
      float sparkNdcX = sparkScreenX / static_cast<float>(Win32Window::kClientWidth) * 2.0f - 1.0f;
      float sparkNdcY = 1.0f - sparkScreenY / static_cast<float>(Win32Window::kClientHeight) * 2.0f;
      Matrix4x4 invVPForSpark = Inverse(scene.camera_->GetViewProjectionMatrix());
      Vector3 sparkNear = TransformPoint({sparkNdcX, sparkNdcY, 0.0f}, invVPForSpark);
      Vector3 sparkFar = TransformPoint({sparkNdcX, sparkNdcY, 1.0f}, invVPForSpark);
      Vector3 sparkDir = Normalize(Subtract(sparkFar, sparkNear));
      Vector3 spawnPos = Add(scene.camera_->GetTranslate(), Multiply(1.5f, sparkDir));
      scene.tutorialEffectManager_->EmitAmmoSpark(spawnPos, 1);
    }

    if (!scene.tutorialController_->TryHitBlastProjectile(scene.currentRayOrigin_, scene.currentRayDir_, ctx)) {
      if (scene.currentAimTarget_ == TargetType::TargetBoard && scene.aimedTargetIndex_ >= 0) {
        scene.tutorialController_->OnTargetHit(scene.aimedTargetIndex_, ctx);
      } else {
        scene.EmitTutorialEnvironmentHit(scene.currentRayOrigin_, scene.currentRayDir_);
      }
    }
  }

  if (scene.tutorialController_) {
    scene.tutorialController_->Update(ctx);
  }

  scene.UpdateTargetsAnimation();
  scene.UpdateTutorialTargetHpGauges();
  scene.UpdateTutorialEffects();

  bool isAiming = (scene.currentAimTarget_ == TargetType::TargetBoard);
  if (scene.tutorialPlayerController_) {
    scene.tutorialPlayerController_->UpdateCrosshair(scene.currentMousePos_, isAiming);
    scene.tutorialPlayerController_->UpdateUI(*scene.camera_, static_cast<float>(Win32Window::kClientWidth), static_cast<float>(Win32Window::kClientHeight));
  }

  if (scene.tutorialHud_ && scene.tutorialController_ && scene.tutorialPlayerController_) {
    int stepIdx = static_cast<int>(scene.tutorialController_->GetCurrentStep());
    std::vector<float> stepProgresses = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f };
    std::vector<bool> stepCleared(7, false);
    for (int i = 0; i < 7; ++i) {
      stepCleared[i] = (i < stepIdx);
    }

    // ステップに応じた操作説明スプライトの切り替え（タイトル簡易版消滅後にフェードイン）
    scene.tutorialControlAlpha_ = (std::min)(1.0f, scene.tutorialControlAlpha_ + ApplicationConfig::kDeltaTime * 4.0f);
    switch (scene.tutorialController_->GetCurrentStep()) {
    case TutorialController::Step::ShootTarget:
    case TutorialController::Step::AmmoDrop:
      scene.showTutorialStepControl_ = true;
      scene.tutorialHud_->SetShowControlSprite(false);
      if (scene.tutorialStepControlSprite_) {
        scene.tutorialStepControlSprite_->SetTexture(scene.tutorialShotControlPath_);
      }
      break;
    case TutorialController::Step::SwitchWeapon:
      scene.showTutorialStepControl_ = true;
      scene.tutorialHud_->SetShowControlSprite(false);
      if (scene.tutorialStepControlSprite_) {
        scene.tutorialStepControlSprite_->SetTexture(scene.tutorialSwitchControlPath_);
      }
      break;
    case TutorialController::Step::Reload:
      scene.showTutorialStepControl_ = true;
      scene.tutorialHud_->SetShowControlSprite(false);
      if (scene.tutorialStepControlSprite_) {
        scene.tutorialStepControlSprite_->SetTexture(scene.tutorialReloadControlPath_);
      }
      break;
    case TutorialController::Step::Cover:
      scene.showTutorialStepControl_ = true;
      scene.tutorialHud_->SetShowControlSprite(false);
      if (scene.tutorialStepControlSprite_) {
        scene.tutorialStepControlSprite_->SetTexture(scene.tutorialHideControlPath_);
      }
      break;
    case TutorialController::Step::SpecialAmmo:
    case TutorialController::Step::Timer:
    case TutorialController::Step::Completed:
      scene.showTutorialStepControl_ = false;
      scene.tutorialHud_->SetShowControlSprite(true);
      break;
    }
    if (scene.showTutorialStepControl_ && scene.tutorialStepControlSprite_) {
      scene.tutorialStepControlSprite_->SetTranslate(scene.controlSpriteSettings_.translate_);
      scene.tutorialStepControlSprite_->SetScale(scene.controlSpriteSettings_.scale_);
      scene.tutorialStepControlSprite_->SetColor({ 1.0f, 1.0f, 1.0f, scene.tutorialControlAlpha_ });
      scene.tutorialStepControlSprite_->Update();
    }

    // ステップに応じたチュートリアルテキストスプライトの切り替え
    scene.showTutorialText_ = true;
    if (scene.tutorialTextSprite_) {
      switch (scene.tutorialController_->GetCurrentStep()) {
      case TutorialController::Step::ShootTarget:
        scene.tutorialTextSprite_->SetTexture(scene.tutorialShotTextPath_);
        break;
      case TutorialController::Step::AmmoDrop:
        scene.tutorialTextSprite_->SetTexture(scene.tutorialDropTextPath_);
        break;
      case TutorialController::Step::SwitchWeapon:
        scene.tutorialTextSprite_->SetTexture(scene.tutorialSwitchTextPath_);
        break;
      case TutorialController::Step::Reload:
        scene.tutorialTextSprite_->SetTexture(scene.tutorialReloadTextPath_);
        break;
      case TutorialController::Step::Cover:
        scene.tutorialTextSprite_->SetTexture(scene.tutorialHideTextPath_);
        break;
      case TutorialController::Step::SpecialAmmo:
        if (scene.tutorialController_->GetSpecialSubPhase() == 0) {
          scene.tutorialTextSprite_->SetTexture(scene.tutorialJammingTextPath_);
        } else {
          scene.tutorialTextSprite_->SetTexture(scene.tutorialBlastTextPath_);
        }
        break;
      case TutorialController::Step::Timer:
      case TutorialController::Step::Completed:
        scene.tutorialTextSprite_->SetTexture(scene.tutorialTimeTextPath_);
        break;
      }
      scene.tutorialTextSprite_->SetTranslate(scene.tutorialTextSpriteSettings_.translate_);
      scene.tutorialTextSprite_->SetScale(scene.tutorialTextSpriteSettings_.scale_);
      scene.tutorialTextSprite_->SetColor({ 1.0f, 1.0f, 1.0f, scene.tutorialControlAlpha_ });
      scene.tutorialTextSprite_->Update();
    }

    scene.tutorialHud_->UpdateLifeGauge(scene.tutorialPlayerController_->GetHp(), scene.tutorialPlayerController_->GetMaxHp(), scene.tutorialLifeBlinkTimer_);
    scene.tutorialHud_->UpdateScoreAndGuides(0, scene.tutorialPlayerController_->IsCovering());
    scene.tutorialHud_->UpdateGameplayProgressBar(
        scene.tutorialController_->GetProgressValue(),
        static_cast<float>(TutorialController::kTotalSteps),
        stepProgresses, stepCleared, false, false, scene.tutorialLifeBlinkTimer_);
    scene.tutorialHud_->UpdateGameplayTimer(scene.tutorialController_->GetDisplayTimer());
  }

  if (scene.tutorialController_ && scene.tutorialController_->IsFinished()) {
    scene.ChangePhaseState(std::make_unique<ExitingTutorialPhaseState>());
  }
}

void TitleScene::ExitingTutorialPhaseState::OnEnter(TitleScene& scene) {
  scene.tutorialTransitionTimer_ = 0.0f;
  scene.showTutorialStepControl_ = false;
  if (scene.tutorialHud_) {
    scene.tutorialHud_->SetShowControlSprite(true);
  }
  scene.projectiles_.clear();
  scene.isAutoCovering_ = false;
  scene.isCovering_ = false;
  scene.tutorialDamageGrayscale_ = 0.0f;
  scene.tutorialRadialBlurTimer_ = 0.0f;
  scene.tutorialRandomNoiseTimer_ = 0.0f;
  scene.tutorialCameraShakeTimer_ = 0.0f;
  PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeCopy);
  PostProcessManager::GetInstance()->SetStrength(1.0f);

  if (scene.tutorialPlayerController_) {
    scene.tutorialPlayerController_->ResetState(true);
    scene.tutorialPlayerController_->ClearDropEffects();
  }

  // 的の色・タイプを通常に戻して起こす
  for (auto& target : scene.targetBoards_) {
    target.color_ = { 1.0f, 1.0f, 1.0f, 1.0f };
    target.hp_ = 1;
    target.maxHp_ = 1;
    target.isElite_ = false;
    target.preventAutoRise_ = false;
    target.isInvincible_ = false;
    if (target.object_) {
      target.object_->SetColor(target.color_);
    }
    if (!target.state_ || !target.state_->CanBeShot()) {
      target.ChangeState(std::make_unique<RisingTargetState>());
    }
  }
}

void TitleScene::ExitingTutorialPhaseState::Update(TitleScene& scene) {
  scene.tutorialTransitionTimer_ += ApplicationConfig::kDeltaTime;
  float t = std::clamp(scene.tutorialTransitionTimer_ / kTutorialFadeDuration, 0.0f, 1.0f);
  scene.tutorialUiAlpha_ = 1.0f - t;
  scene.titleUiAlpha_ = t;

  if (scene.titleTextSprite_) {
    scene.titleTextSprite_->SetColor({ 1.0f, 1.0f, 1.0f, scene.titleUiAlpha_ });
  }
  if (scene.controlSprite_) {
    scene.controlSprite_->SetColor({ 1.0f, 1.0f, 1.0f, scene.titleUiAlpha_ });
  }

  // 戦闘UIを薄く消す
  if (scene.tutorialPlayerController_) {
    scene.tutorialPlayerController_->ApplyUiAlpha(scene.tutorialUiAlpha_);
  }
  if (scene.tutorialHud_) {
    scene.tutorialHud_->ApplyUiAlpha(scene.tutorialUiAlpha_);
  }
  if (scene.showTutorialText_ && scene.tutorialTextSprite_) {
    scene.tutorialTextSprite_->SetTranslate(scene.tutorialTextSpriteSettings_.translate_);
    scene.tutorialTextSprite_->SetScale(scene.tutorialTextSpriteSettings_.scale_);
    scene.tutorialTextSprite_->SetColor({ 1.0f, 1.0f, 1.0f, scene.tutorialUiAlpha_ });
    scene.tutorialTextSprite_->Update();
  }

  // 各看板を起こす
  const float maxAngle = std::numbers::pi_v<float> * 0.5f;
  float boardAngle = maxAngle * (1.0f - t);
  scene.startBoardObjectSettings_.fallAngle_ = boardAngle;
  if (scene.startBoardObject_) {
    Vector3 rot = scene.startBoardObjectSettings_.rotation_;
    rot.x += boardAngle;
    scene.startBoardObject_->SetRotation(rot);
  }
  scene.tutorialBoardSettings_.fallAngle_ = boardAngle;
  if (scene.tutorialBoardObject_) {
    Vector3 rot = scene.tutorialBoardSettings_.rotation_;
    rot.x += boardAngle;
    scene.tutorialBoardObject_->SetRotation(rot);
  }

  scene.UpdateCover();
  scene.UpdateTargetsAnimation();
  scene.UpdateCrosshairAndRaycast();

  if (scene.tutorialTransitionTimer_ >= kTutorialFadeDuration) {
    scene.isTutorialUiActive_ = false;
    scene.showTutorialStepControl_ = false;
    scene.showTutorialText_ = false;
    if (scene.tutorialHud_) {
      scene.tutorialHud_->SetShowControlSprite(false);
    }
    scene.titleUiAlpha_ = 1.0f;
    scene.tutorialUiAlpha_ = 0.0f;
    scene.startBoardObjectSettings_.state_ = StartBoardState::Standing;
    scene.startBoardObjectSettings_.fallAngle_ = 0.0f;
    scene.tutorialBoardSettings_.state_ = StartBoardState::Standing;
    scene.tutorialBoardSettings_.fallAngle_ = 0.0f;
    scene.idleTimer_ = 0.0f;
    scene.ChangePhaseState(std::make_unique<MainPhaseState>());
  }
}

class TitleScene::TransitionOutPhaseState final : public TitleScene::ITitlePhaseState {
public:
  void OnEnter(TitleScene& scene) override {
    scene.transitionTimer_ = 0.0f;
    scene.projectiles_.clear();
    ParticleManager::GetInstance()->ClearAllParticles();
    scene.isAutoCovering_ = false;
    scene.isCovering_ = false;
  }

  void Update(TitleScene& scene) override {
    // カバー中に遷移が始まった場合もカメラが自然な高さに戻るようにカバー更新だけ行う
    scene.isCovering_ = false;
    scene.UpdateCover();
    scene.UpdateTransitionOut();
  }

  bool IsTransitionOut() const override { return true; }
};

void TitleScene::ChangePhaseState(std::unique_ptr<ITitlePhaseState> nextState) {
  phaseState_ = std::move(nextState);
  if (phaseState_) {
    phaseState_->OnEnter(*this);
  }
}

void TitleScene::Initialize() {
#ifdef USE_IMGUI
  ShowCursor(TRUE);
#else
  ShowCursor(FALSE);
#endif

  ChangePhaseState(std::make_unique<IntroBlinkPhaseState>());
  introTimer_ = 0.0f;
  transitionTimer_ = 0.0f;
  idleTimer_ = 0.0f;
  isStartingDemo_ = false;
  GameSession::GetInstance().SetDemoMode(false);
  POINT pt;
  GetCursorPos(&pt);
  ScreenToClient(Win32Window::GetInstance()->GetHwnd(), &pt);
  lastRecordedMousePos_ = { static_cast<float>(pt.x), static_cast<float>(pt.y) };
  demoCursorPos_ = lastRecordedMousePos_;

  // 入場演出開始時：画面全体を完全ブラックアウト（暗転）状態に設定
  PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeVignette);
  PostProcessManager::GetInstance()->SetVignetteParams(0.0f, 5.0f);

  // カメラ生成
  camera_ = std::make_unique<Camera>(); // メモリ確保と同時にスマートポインタ化
  camera_->Initialize();
  camera_->SetTranslate(cameraSettings_.translate);
  camera_->SetRotate(cameraSettings_.rotate);
  camera_->SetFovY(cameraSettings_.fovY * (std::numbers::pi_v<float> / 180.0f));

  debugCamera_.Initialize();

  Object3dCommon::GetInstance()->SetDefaultCamera(camera_.get());

  // ライト設定の適用（終了時に復元するため元の設定を保存）
  {
    auto* lightMgr = LightManager::GetInstance();
    savedDirectionalLight_ = lightMgr->GetDirectionalLightData();
    savedPointLight_ = lightMgr->GetPointLightData();
    savedSpotLight_ = lightMgr->GetSpotLightData();

    lightMgr->SetDirectionalLightColor(directionalLightSettings_.color);
    Vector3 dir = directionalLightSettings_.direction;
    if (Length(dir) > 0.0001f) {
      lightMgr->SetDirectionalLightDirection(Normalize(dir));
    }
    lightMgr->SetDirectionalLightIntensity(directionalLightSettings_.intensity);

    // ポイントライトは無効化
    PointLight disabledPoint = savedPointLight_;
    disabledPoint.intensity = 0.0f;
    lightMgr->SetPointLightData(disabledPoint);

    // スポットライト初期適用
    UpdateSpotLight();
  }

  // モデル読み込み
  ModelManager::GetInstance()->LoadModel(floorModelDirectory_, floorModelPath_);
  ModelManager::GetInstance()->LoadModel(backWallModelDirectory_, backWallModelPath_);
  ModelManager::GetInstance()->LoadModel(playerCoverModelDirectory_, playerCoverModelPath_);
  ModelManager::GetInstance()->LoadModel(targetCoverModelDirectory_, targetCoverModelPath_);
  ModelManager::GetInstance()->LoadModel(startBoardModelDirectory_, startBoardModelPath_);
  ModelManager::GetInstance()->LoadModel(targetBoardModelDirectory_, targetBoardModelPath_);
  ModelManager::GetInstance()->LoadModel("Resources/Assets/Models/ShootingScene/bullet", "bullet.obj");

  // テクスチャ読み込み
  TextureManager::GetInstance()->LoadTexture(tilePath_);
  TextureManager::GetInstance()->LoadTexture(startBoardTexPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialBoardTexPath_);
  TextureManager::GetInstance()->LoadTexture(titleTextPath_);
  TextureManager::GetInstance()->LoadTexture(controlPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialShotControlPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialSwitchControlPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialReloadControlPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialHideControlPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialShotTextPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialDropTextPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialSwitchTextPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialReloadTextPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialHideTextPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialJammingTextPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialBlastTextPath_);
  TextureManager::GetInstance()->LoadTexture(tutorialTimeTextPath_);
  TextureManager::GetInstance()->LoadTexture(crosshairPath_);
  TextureManager::GetInstance()->LoadTexture("ui/enemyHpFrame.png");

  // オブジェクトの初期化
  /// === タイル画像をタイリングするためにUVスケールを設定 ===
  // --- フロアオブジェクト生成 ---
  floorObject_ = std::make_unique<Object3d>();
  floorObject_->Initialize();
  floorObject_->SetModel(floorModelPath_);
  floorObject_->SetOverrideTexturePath(tilePath_);
  floorObject_->SetDissolveMaskTexture("masks/noise0.png");
  floorObject_->SetUvScale(floorObjectSettings_.uvScale_);
  floorObject_->SetTranslate(floorObjectSettings_.position_);
  floorObject_->SetScale(floorObjectSettings_.scale_);
  floorObject_->SetCamera(camera_.get());

  // --- バックウォールオブジェクト生成 ---
  backWallObject_ = std::make_unique<Object3d>();
  backWallObject_->Initialize();
  backWallObject_->SetModel(backWallModelPath_);
  backWallObject_->SetOverrideTexturePath(tilePath_);
  backWallObject_->SetDissolveMaskTexture("masks/noise0.png");
  backWallObject_->SetUvScale(backWallObjectSettings_.uvScale_);
  backWallObject_->SetTranslate(backWallObjectSettings_.position_);
  backWallObject_->SetScale(backWallObjectSettings_.scale_);
  backWallObject_->SetCamera(camera_.get());

  // --- 背景遮蔽壁オブジェクト生成（ディゾルブ解体時の初期クリア色露出防止） ---
  backdropWallObject_ = std::make_unique<Object3d>();
  backdropWallObject_->Initialize();
  backdropWallObject_->SetModel(backWallModelPath_);
  backdropWallObject_->SetOverrideTexturePath("white.png");
  backdropWallObject_->SetColor(backdropWallSettings_.color_);
  backdropWallObject_->SetTranslate(backdropWallSettings_.position_);
  backdropWallObject_->SetScale(backdropWallSettings_.scale_);
  backdropWallObject_->SetCamera(camera_.get());

  // --- プレイヤーカバーオブジェクト生成 ---
  playerCoverObject_ = std::make_unique<Object3d>();
  playerCoverObject_->Initialize();
  playerCoverObject_->SetModel(playerCoverModelPath_);
  playerCoverObject_->SetOverrideTexturePath(tilePath_);
  playerCoverObject_->SetDissolveMaskTexture("masks/noise0.png");
  playerCoverObject_->SetUvScale(playerCoverObjectSettings_.uvScale_);
  playerCoverObject_->SetTranslate(playerCoverObjectSettings_.position_);
  playerCoverObject_->SetCamera(camera_.get());

  // --- ターゲットカバーオブジェクト生成 ---
  for (int i = 0; i < 4; ++i) {
    TargetCoverInfo cover;
    cover.object_ = std::make_unique<Object3d>();
    cover.object_->Initialize();
    cover.object_->SetModel(targetCoverModelPath_);
    cover.object_->SetOverrideTexturePath(tilePath_);
    cover.object_->SetDissolveMaskTexture("masks/noise0.png");
    cover.object_->SetUvScale(cover.uvScale_);
    cover.object_->SetCamera(camera_.get());
    cover.position_ = coverConfigs_[i].pos;
    if (coverConfigs_[i].isVertical) {
      // 縦長: Z軸90度回転、AABBサイズ(幅1.0m, 高さ1.8m, 奥行0.5m)
      cover.rotation_ = kCoverVerticalRotate;
      cover.aabbSize_ = kCoverVerticalSize;
    }
    cover.object_->SetTranslate(cover.position_);
    cover.object_->SetRotation(cover.rotation_);
    targetCovers_.push_back(std::move(cover));
  }
  /// === ここまで ===

  // --- スタートボードオブジェクト生成 ---
  startBoardObject_ = std::make_unique<Object3d>();
  startBoardObject_->Initialize();
  startBoardObject_->SetModel(startBoardModelPath_);
  startBoardObject_->SetOverrideTexturePath(startBoardTexPath_);
  startBoardObject_->SetDissolveMaskTexture("masks/noise0.png");
  startBoardObject_->SetTranslate(startBoardObjectSettings_.position_);
  startBoardObject_->SetRotation(startBoardObjectSettings_.rotation_);
  startBoardObject_->SetCamera(camera_.get());

  // --- チュートリアルボードオブジェクト生成 ---
  tutorialBoardObject_ = std::make_unique<Object3d>();
  tutorialBoardObject_->Initialize();
  tutorialBoardObject_->SetModel(startBoardModelPath_);
  tutorialBoardObject_->SetOverrideTexturePath(tutorialBoardTexPath_);
  tutorialBoardObject_->SetDissolveMaskTexture("masks/noise0.png");
  tutorialBoardObject_->SetTranslate(tutorialBoardSettings_.position_);
  tutorialBoardObject_->SetRotation(tutorialBoardSettings_.rotation_);
  tutorialBoardObject_->SetScale(tutorialBoardSettings_.scale_);
  tutorialBoardObject_->SetCamera(camera_.get());

  // --- ターゲットボードオブジェクト生成 ---
  for (int i = 0; i < 4; ++i) {
    TargetBoardInfo info;
    info.object_ = std::make_unique<Object3d>();
    info.object_->Initialize();
    info.object_->SetModel(targetBoardModelPath_);
    info.object_->SetDissolveMaskTexture("masks/noise0.png");
    info.basePosition_ = configs_[i].pos;
    info.isMoving_ = configs_[i].isMoving;
    info.moveSpeed_ = configs_[i].speed;
    info.moveAmplitude_ = 1.0f; // ±1.0m (計2m往復)
    info.object_->SetTranslate(info.basePosition_);
    info.object_->SetRotation(info.rotation_);
    info.object_->SetCamera(camera_.get());
    info.ChangeState(std::make_unique<StandingTargetState>());

    // HPゲージ用スプライト生成（本編と同じ構造）
    info.hpBgSprite_ = std::make_unique<Sprite>();
    info.hpBgSprite_->Initialize("white.png");
    info.hpBgSprite_->SetAnchorPoint({0.0f, 0.5f});
    info.hpBgSprite_->SetColor({0.08f, 0.08f, 0.08f, 0.85f});

    info.hpDamageSprite_ = std::make_unique<Sprite>();
    info.hpDamageSprite_->Initialize("white.png");
    info.hpDamageSprite_->SetAnchorPoint({0.0f, 0.5f});
    info.hpDamageSprite_->SetColor({1.0f, 0.2f, 0.1f, 0.9f});

    info.hpFillSprite_ = std::make_unique<Sprite>();
    info.hpFillSprite_->Initialize("white.png");
    info.hpFillSprite_->SetAnchorPoint({0.0f, 0.5f});
    info.hpFillSprite_->SetColor({1.0f, 0.85f, 0.1f, 1.0f});

    info.hpFrameSprite_ = std::make_unique<Sprite>();
    info.hpFrameSprite_->Initialize("ui/enemyHpFrame.png");
    info.hpFrameSprite_->SetAnchorPoint({0.5f, 0.5f});
    info.hpFrameSprite_->SetScale({84.0f, 16.0f});

    targetBoards_.push_back(std::move(info));
  }

  // スプライトの初期化
  // --- タイトルテキストスプライト生成 ---
  titleTextSprite_ = std::make_unique<Sprite>();
  titleTextSprite_->Initialize(titleTextPath_);
  titleTextSprite_->SetAnchorPoint({0.5f, 0.5f});
  titleTextSprite_->SetTranslate(titleTextSpriteSettings_.translate_);
  titleTextSprite_->SetScale(titleTextSpriteSettings_.scale_);

  // --- コントロールスプライト生成 ---
  controlSprite_ = std::make_unique<Sprite>();
  controlSprite_->Initialize(controlPath_);
  controlSprite_->SetAnchorPoint({0.5f, 0.5f});
  controlSprite_->SetTranslate(controlSpriteSettings_.translate_);
  controlSprite_->SetScale(controlSpriteSettings_.scale_);

  // --- クロスヘアスプライト生成 ---
  crosshairSprite_ = std::make_unique<Sprite>();
  crosshairSprite_->Initialize(crosshairPath_);
  crosshairSprite_->SetAnchorPoint({0.5f, 0.5f});
  crosshairSprite_->SetColor(crosshairSpriteSettings_.colorNoAim_);

  // TitleScene.cpp (Initialize関数内)
  TextureManager::GetInstance()->LoadTexture("white.png");
  // 敵弾トレイルエフェクトのセットアップ
  {
    std::string groupName = "BulletTrail_Normal";
    ParticleManager::GetInstance()->CreateParticleGroup(groupName, "white.png");
    Transform t = {{1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    ParticleEmitter emitter(t, 1, 0.1f);
    emitter.SetIsEmit(false);
    emitter.SetIsEffectMode(false);
    ParticleGenerateSettings gs;
    gs.fixedLifeTime = 0.3f;
    gs.fixedColor = {0.9f, 0.95f, 1.0f, 0.85f};
    emitter.SetGenerateSettings(gs);
    emitter.SetShapeType(ParticleShapeType::Cylinder);
    if (auto *cs = emitter.GetCylinderShape()) {
      CylinderSettings csSettings;
      csSettings.height = 0.12f;
      csSettings.topRadius = { 0.45f, 0.45f };
      csSettings.bottomRadius = { 0.45f, 0.45f };
      csSettings.startAngle = 0.0f;
      csSettings.endAngle = 180.0f; // 半円状
      csSettings.division = 24;
      csSettings.verticalDivision = 1;
      csSettings.topColor = { 0.9f, 0.95f, 1.0f, 0.85f };
      csSettings.bottomColor = { 0.8f, 0.9f, 1.0f, 0.7f };
      csSettings.fadeStartAlpha = 1.0f;
      csSettings.fadeEndAlpha = 1.0f;
      csSettings.fadeRange = 0.15f; // 両端フェード
      csSettings.alphaReference = 0.0f;
      cs->SetSettings(csSettings);
    }
    ParticleManager::GetInstance()->SetEmitter(groupName, emitter);
  }

  // --- チュートリアル用エフェクト・HUD・プレイヤー制御の初期化 ---
  tutorialEffectManager_ = std::make_unique<ShootingEffectManager>();
  tutorialEffectManager_->Initialize();

  tutorialHud_ = std::make_unique<ShootingHUD>();
  std::vector<float> tutorialStepMarks = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f };
  tutorialHud_->Initialize(tutorialStepMarks, static_cast<float>(TutorialController::kTotalSteps), 3, 0.0f);
  tutorialHud_->SetShowProgressIcons(false);
  tutorialHud_->SetShowEscAndRSprites(false);
  tutorialHud_->SetShowControlSprite(false);

  tutorialPlayerController_ = std::make_unique<ShootingPlayerController>();
  tutorialPlayerController_->Initialize(crosshairPath_);

  tutorialStepControlSprite_ = std::make_unique<Sprite>();
  tutorialStepControlSprite_->Initialize(tutorialShotControlPath_);
  tutorialStepControlSprite_->SetAnchorPoint({0.5f, 0.5f});
  tutorialStepControlSprite_->SetTranslate(controlSpriteSettings_.translate_);
  tutorialStepControlSprite_->SetScale(controlSpriteSettings_.scale_);

  tutorialTextSprite_ = std::make_unique<Sprite>();
  tutorialTextSprite_->Initialize(tutorialShotTextPath_);
  tutorialTextSprite_->SetAnchorPoint({0.5f, 0.5f});
  tutorialTextSprite_->SetTranslate(tutorialTextSpriteSettings_.translate_);
  tutorialTextSprite_->SetScale(tutorialTextSpriteSettings_.scale_);

  tutorialController_ = std::make_unique<TutorialController>();
  isTutorialUiActive_ = false;
  titleUiAlpha_ = 1.0f;
  tutorialUiAlpha_ = 0.0f;
}

void TitleScene::Update() {
  // 入力の更新
  Input::GetInstance()->Update();
  // 3. ImGui処理
#ifdef USE_IMGUI
  UpdateImGui();
#endif

  // カメラの更新処理
  UpdateGameCamera();

  if (phaseState_) {
    phaseState_->Update(*this);
  }

  UpdateSpotLight();

  // オブジェクトの更新
  // --- フロアオブジェクトの更新 ---
  if (floorObject_) {
    floorObject_->Update();
  }

  // --- バックウォールオブジェクトの更新 ---
  if (backWallObject_) {
    backWallObject_->Update();
  }

  // --- 背景遮蔽壁オブジェクトの更新 ---
  if (backdropWallObject_) {
    backdropWallObject_->Update();
  }

  // --- プレイヤーカバーオブジェクトの更新 ---
  if (playerCoverObject_) {
    playerCoverObject_->Update();
  }

  // --- ターゲットカバーオブジェクトの更新 ---
  for (auto &cover : targetCovers_) {
    if (cover.object_) {
      cover.object_->Update();
    }
  }

  // --- スタートボードオブジェクトの更新 ---
  if (startBoardObject_) {
    startBoardObject_->Update();
  }

  // --- チュートリアルボードオブジェクトの更新 ---
  if (tutorialBoardObject_) {
    tutorialBoardObject_->Update();
  }

  // --- ターゲットボードオブジェクトの更新 ---
  for (auto &targetBoardInfo : targetBoards_) {
    if (targetBoardInfo.object_) {
      targetBoardInfo.object_->Update();
    }
  }

  // スプライトの更新
  // --- タイトルテキストスプライトの更新 ---
  if (titleTextSprite_) {
    titleTextSprite_->Update();
  }

  // --- コントロールスプライトの更新 ---
  if (controlSprite_) {
    controlSprite_->Update();
  }

  // --- パーティクルの更新 ---
  ParticleManager::GetInstance()->SetIsUpdate(true);
  ParticleManager::GetInstance()->SetUseBillboard(
      false); // 3DシリンダーなのでBillboardはOFF
  ParticleManager::GetInstance()->Update(*camera_, ApplicationConfig::kDeltaTime);
}

void TitleScene::Draw() {
  // オブジェクトの描画
  // 描画設定
  Object3dCommon::GetInstance()->SetCommonDrawSettings(
      static_cast<BlendState>(currentBlendMode_));

  // 背景遮蔽壁を描画（遷移中に手前の壁・床がディゾルブしても、奥の初期クリア色が露出しないよう背後を完全に覆う）
  if (phaseState_ && phaseState_->IsTransitionOut() && backdropWallObject_) {
      backdropWallObject_->Draw();
  }

  // フロアオブジェクトを描画
  if (floorObject_) {
      DrawObjectWithTransition(floorObject_.get(), floorTransition_.startTime, floorTransition_.duration);
  }

  // バックウォールオブジェクトを描画
  if (backWallObject_) {
      DrawObjectWithTransition(backWallObject_.get(), backWallTransition_.startTime, backWallTransition_.duration);
  }

  // プレイヤーカバーオブジェクトを描画
  if (playerCoverObject_) {
      DrawObjectWithTransition(playerCoverObject_.get(), coverTransition_.startTime, coverTransition_.duration);
  }

  // ターゲットカバーオブジェクトを描画
  for (size_t i = 0; i < targetCovers_.size(); ++i) {
      if (!targetCovers_[i].object_) { continue; }
      DrawObjectWithTransition(targetCovers_[i].object_.get(), coverTransition_.startTime + kTargetMultiply + i * kTargetMultiply, coverTransition_.duration);
  }

  // スタートボードオブジェクトを描画
  if (startBoardObject_) {
      DrawObjectWithTransition(startBoardObject_.get(), boardTransition_.startTime, boardTransition_.duration);
  }

  // チュートリアルボードオブジェクトを描画
  if (tutorialBoardObject_) {
      DrawObjectWithTransition(tutorialBoardObject_.get(), boardTransition_.startTime, boardTransition_.duration);
  }

  // ターゲットボードオブジェクトを描画
  for (size_t i = 0; i < targetBoards_.size(); ++i) {
      if (!targetBoards_[i].object_) { continue; }
      DrawObjectWithTransition(targetBoards_[i].object_.get(), boardTransition_.startTime + kTargetMultiply + i * kTargetMultiply, boardTransition_.duration);
  }

  // 弾の描画
  for (auto &p : projectiles_) {
    if (!p->IsDead()) {
      p->Draw(0);
    }
  }

  // パーティクルの描画
  ParticleManager::GetInstance()->Draw(BlendMode::BlendState::kBlendModeAdd);

  // スプライトの描画
  // 描画設定
  SpriteCommon::GetInstance()->SetCommonDrawSettings(
      static_cast<BlendState>(currentBlendMode_));

  if (isTutorialUiActive_) {
    // チュートリアル中・遷移中の戦闘UI描画
    if (tutorialHud_ && tutorialPlayerController_) {
      tutorialHud_->DrawCover(tutorialPlayerController_->IsCovering());
      tutorialHud_->DrawGameplayBackgrounds();
      tutorialHud_->DrawLifeGauge(tutorialPlayerController_->GetHp(), tutorialPlayerController_->GetMaxHp());
      tutorialPlayerController_->DrawAmmoAndWeaponUI();
      tutorialHud_->DrawProgressBar();
      DrawTutorialTargetHpGauges();
      for (auto& p : projectiles_) {
        if (p && !p->IsDead()) {
          p->DrawHpGauge();
        }
      }
      tutorialPlayerController_->DrawDropEffects();
      tutorialHud_->DrawScoreAndGuides();
      if (showTutorialStepControl_ && tutorialStepControlSprite_) {
        tutorialStepControlSprite_->Draw();
      }
      if (showTutorialText_ && tutorialTextSprite_) {
        tutorialTextSprite_->Draw();
      }
      tutorialHud_->DrawTimer(true);
      tutorialPlayerController_->DrawCrosshair();
    }
    // タイトル・簡易操作説明（フェード中）
    if (titleUiAlpha_ > 0.001f) {
      if (titleTextSprite_) { titleTextSprite_->Draw(); }
      if (controlSprite_) { controlSprite_->Draw(); }
    }
  } else {
    // クロスヘアスプライトを描画
    if (crosshairSprite_) {
      crosshairSprite_->Draw();
    }

    // タイトルテキストを描画
    if (titleTextSprite_) {
      titleTextSprite_->Draw();
    }

    // コントロールスプライトを描画
    if (controlSprite_) {
      controlSprite_->Draw();
    }
  }
}

void TitleScene::Finalize() {
  // ライトを元の設定に復元
  auto* lightMgr = LightManager::GetInstance();
  lightMgr->SetDirectionalLightData(savedDirectionalLight_);
  lightMgr->SetPointLightData(savedPointLight_);
  lightMgr->SetSpotLightData(savedSpotLight_);

  // Object3dCommonの参照をクリア（次のシーン切り替え前に）
  Object3dCommon::GetInstance()->SetDefaultCamera(nullptr);

  floorObject_.reset();
  backWallObject_.reset();
  playerCoverObject_.reset();
  targetCovers_.clear();
  startBoardObject_.reset();
  tutorialBoardObject_.reset();
  targetBoards_.clear();
  titleTextSprite_.reset();
  controlSprite_.reset();
  crosshairSprite_.reset();
  projectiles_.clear();
  if (tutorialPlayerController_) {
    tutorialPlayerController_->Finalize();
    tutorialPlayerController_.reset();
  }
  tutorialHud_.reset();
  tutorialEffectManager_.reset();
  tutorialStepControlSprite_.reset();
  tutorialTextSprite_.reset();
  tutorialController_.reset();
  // --- パーティクルのクリア ---
  ParticleManager::GetInstance()->ClearAllParticles();
}

void TitleScene::UpdateCrosshairAndRaycast() {
  // 1. マウス位置取得（デモ開始時は自動エイム座標を使用）
  Vector2 mPos;
  if (isStartingDemo_) {
    mPos = demoCursorPos_;
  } else {
    POINT mousePos;
    GetCursorPos(&mousePos);
    ScreenToClient(Win32Window::GetInstance()->GetHwnd(), &mousePos);
    mPos = { static_cast<float>(mousePos.x), static_cast<float>(mousePos.y) };
  }
  currentMousePos_ = mPos;
  crosshairSprite_->SetTranslate(mPos);
  crosshairSprite_->Update();
  // 2. マウス座標から3D空間のレイ（光線）を算出
  float x = mPos.x / static_cast<float>(Win32Window::kClientWidth) * 2.0f - 1.0f;
  float y = 1.0f - mPos.y / static_cast<float>(Win32Window::kClientHeight) * 2.0f;
  Matrix4x4 invVP = Inverse(camera_->GetViewProjectionMatrix());
  Vector3 nearPos = TransformPoint({x, y, 0.0f}, invVP);
  Vector3 farPos = TransformPoint({x, y, 1.0f}, invVP);
  Vector3 rayDir = Normalize(Subtract(farPos, nearPos));
  currentRayOrigin_ = nearPos;
  currentRayDir_ = rayDir;
  // 3. 看板・的との交差判定（距離による簡易球判定）
  currentAimTarget_ = TargetType::None;
  // カバー中は狙えない仕様
  if (!isCovering_) {
    float closestT = (std::numeric_limits<float>::max)();
    TargetType closestHit = TargetType::None;
    float t = 0.0f;

    // 敵側カバー (横:幅1.8m, 高さ1.0m, 奥行0.5m, 縦:幅1.0m, 高さ1.8m, 奥行0.5m)
    for (const auto &cover : targetCovers_) {
      if (!cover.object_) { continue; }
      AABB box = MakeAABB(cover.position_, cover.aabbSize_);
      if (IntersectRayAABB(nearPos, rayDir, box, t) && t < closestT) {
        closestT = t;
        closestHit = TargetType::Cover;
      }
    }
    // START看板との判定 (幅3.0m, 高さ1.5m, 奥行0.3m)
    if (startBoardObject_ &&
        startBoardObjectSettings_.state_ == StartBoardState::Standing) {
      Vector3 startBoardCenter = startBoardObject_->GetTranslate();
      startBoardCenter.y += startBoardObjectSettings_.aabbSize_.y * 0.5f +
                            0.75f; // 高さの中心を計算
      AABB box =
          MakeAABB(startBoardCenter, startBoardObjectSettings_.aabbSize_);
      if (IntersectRayAABB(nearPos, rayDir, box, t) && t < closestT) {
        closestT = t;
        closestHit = TargetType::StartBoard;
      }
    }
    // チュートリアル看板との判定
    if (!isTutorialUiActive_ && tutorialBoardObject_ &&
        tutorialBoardSettings_.state_ == StartBoardState::Standing) {
      Vector3 scaledSize = {
          tutorialBoardSettings_.baseAabbSize_.x * tutorialBoardSettings_.scale_.x,
          tutorialBoardSettings_.baseAabbSize_.y * tutorialBoardSettings_.scale_.y,
          tutorialBoardSettings_.baseAabbSize_.z * tutorialBoardSettings_.scale_.z
      };
      Vector3 tutCenter = tutorialBoardObject_->GetTranslate();
      tutCenter.y += scaledSize.y * 0.5f + 0.75f * tutorialBoardSettings_.scale_.y;
      AABB box = MakeAABB(tutCenter, scaledSize);
      if (IntersectRayAABB(nearPos, rayDir, box, t) && t < closestT) {
        closestT = t;
        closestHit = TargetType::TutorialBoard;
      }
    }
    // 的4体の判定 (幅1.0m, 高さ1.5m, 奥行0.3m)
    aimedTargetIndex_ = -1;
    for (size_t i = 0; i < targetBoards_.size(); ++i) {
      if (!targetBoards_[i].object_) { continue; }
      if (!targetBoards_[i].state_ || !targetBoards_[i].state_->CanBeShot()) { continue; }
      // 現在の座標を取得してAABB判定（移動中も正確に追従）
      Vector3 targetCenter =
          targetBoards_[i].object_->GetTranslate();
      targetCenter.y += targetBoards_[i].aabbSize_.y * 0.5f; // 高さの中心を計算
      AABB box = MakeAABB(targetCenter, targetBoards_[i].aabbSize_);
      if (IntersectRayAABB(nearPos, rayDir, box, t) && t < closestT) {
        closestT = t;
        closestHit = TargetType::TargetBoard;
        aimedTargetIndex_ = static_cast<int>(i);
      }
    }

    // --- 最終結果の反映 ---
    // 一番手前にあるオブジェクトの種類を代入
    currentAimTarget_ = closestHit;
  }
  // 4. クロスヘアの色変更(狙えている時は赤、外れ or カバー中は緑)
  if (currentAimTarget_ != TargetType::None &&
      currentAimTarget_ != TargetType::Cover) {
    crosshairSprite_->SetColor(crosshairSpriteSettings_.colorAim_); // 赤
  } else {
    crosshairSprite_->SetColor(crosshairSpriteSettings_.colorNoAim_); // 緑
  }
}

void TitleScene::UpdateCover() {
  // 手動（SPACEキー）または 自動カバー判定 のどちらかが有効ならカバー
  isCovering_ = Input::GetInstance()->IsKeyDown(DIK_SPACE) || isAutoCovering_;
  // カバー目標値へ向けてスムーズにしゃがむ / 立ち上がる
  float targetOffset = isCovering_ ? kCoverYTarget : 0.0f;
  coverYOffset_ += (targetOffset - coverYOffset_) * 0.15f;
  Vector3 camPos = cameraSettings_.translate;
  camPos.y += coverYOffset_;
  camera_->SetTranslate(camPos);
  // UI
  Vector2 titlePos = titleTextSpriteSettings_.translate_;
  titlePos.y += coverYOffset_ * 80.0f;
  titleTextSprite_->SetTranslate(titlePos);
  Vector2 controlPos = controlSpriteSettings_.translate_;
  controlPos.y += coverYOffset_ * 40.0f;
  controlSprite_->SetTranslate(controlPos);
}

void TitleScene::UpdatePlayerShot() {
  // カバー中でなく、左クリックが押されたら射撃（無限弾薬）
  if (!isCovering_ && Input::GetInstance()->IsMouseButtonTriggered(0)) {
    if (currentAimTarget_ == TargetType::StartBoard) { // START看板
      startBoardObjectSettings_.state_ = StartBoardState::Falling;
      EmitTutorialEnvironmentHit(currentRayOrigin_, currentRayDir_);
    } else if (currentAimTarget_ == TargetType::TutorialBoard) { // チュートリアル看板
      tutorialBoardSettings_.state_ = StartBoardState::Falling;
      isStartingDemo_ = false;
      GameSession::GetInstance().SetDemoMode(false);
      EmitTutorialEnvironmentHit(currentRayOrigin_, currentRayDir_);
    } else if (currentAimTarget_ == TargetType::TargetBoard) { // 的
      if (aimedTargetIndex_ >= 0 &&
          aimedTargetIndex_ < (int)targetBoards_.size()) {
        if (tutorialEffectManager_ && targetBoards_[aimedTargetIndex_].object_) {
          Vector3 hitPos = targetBoards_[aimedTargetIndex_].object_->GetTranslate();
          hitPos.y += targetBoards_[aimedTargetIndex_].aabbSize_.y * 0.5f;
          tutorialEffectManager_->EmitPlayerHit(hitPos);
        }
        if (targetBoards_[aimedTargetIndex_].state_) {
          targetBoards_[aimedTargetIndex_].state_->OnShot(targetBoards_[aimedTargetIndex_]);
        }
      }
    } else {
      // カバー・床・壁への着弾エフェクト
      EmitTutorialEnvironmentHit(currentRayOrigin_, currentRayDir_);
    }
  }
}

void TitleScene::UpdateTargetsAnimation() {
  for (auto &target : targetBoards_) {
    if (target.state_) {
      target.state_->Update(target, ApplicationConfig::kDeltaTime);
    }
    // オブジェクトの回転に反映（X軸回転で奥へ倒す）
    if (target.object_) {
      Vector3 rot = target.rotation_;
      rot.x += target.fallAngle_;
      target.object_->SetRotation(rot);
    }
  }
}

void TitleScene::UpdateStartBoardAnimation(bool triggerSceneTransition) {
  const float maxAngle = std::numbers::pi_v<float> * 0.5f;
  if (startBoardObjectSettings_.state_ == StartBoardState::Falling) {
    startBoardObjectSettings_.fallAngle_ += kTargetFallSpeed * ApplicationConfig::kDeltaTime;
    // 倒れ切ったタイミングでシーン遷移
    if (startBoardObjectSettings_.fallAngle_ >= maxAngle) {
      startBoardObjectSettings_.fallAngle_ = maxAngle;
      startBoardObjectSettings_.state_ = StartBoardState::Down;
      if (triggerSceneTransition) {
        StartTransitionOut();
        return;
      }
    }
    // 看板の回転に反映
    if (startBoardObject_) {
      Vector3 rot = startBoardObjectSettings_.rotation_;
      rot.x += startBoardObjectSettings_.fallAngle_;
      startBoardObject_->SetRotation(rot);
    }
  }
}

void TitleScene::UpdateTutorialBoardAnimation() {
  const float maxAngle = std::numbers::pi_v<float> * 0.5f;
  if (tutorialBoardSettings_.state_ == StartBoardState::Falling) {
    tutorialBoardSettings_.fallAngle_ += kTargetFallSpeed * ApplicationConfig::kDeltaTime;
    if (tutorialBoardSettings_.fallAngle_ >= maxAngle) {
      tutorialBoardSettings_.fallAngle_ = maxAngle;
      tutorialBoardSettings_.state_ = StartBoardState::Down;
      if (!isTutorialUiActive_) {
        ChangePhaseState(std::make_unique<EnteringTutorialPhaseState>());
        return;
      }
    }
    if (tutorialBoardObject_) {
      Vector3 rot = tutorialBoardSettings_.rotation_;
      rot.x += tutorialBoardSettings_.fallAngle_;
      tutorialBoardObject_->SetRotation(rot);
    }
  }
}

TutorialController::Context TitleScene::BuildTutorialContext() {
  TutorialController::Context ctx;
  ctx.projectiles = &projectiles_;
  ctx.playerController = tutorialPlayerController_.get();
  ctx.effectManager = tutorialEffectManager_.get();
  ctx.camera = camera_.get();
  ctx.playerBasePos = cameraSettings_.translate;
  ctx.deltaTime = ApplicationConfig::kDeltaTime;

  ctx.triggerCameraShake = [this](float intensity, float duration) {
    tutorialCameraShakeIntensity_ = intensity;
    tutorialCameraShakeDuration_ = duration;
    tutorialCameraShakeTimer_ = duration;
  };
  ctx.triggerDamageGrayscale = [this]() {
    tutorialDamageGrayscale_ = 1.0f;
    PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeGrayscale);
  };
  ctx.triggerBlastRadialBlur = [this](float strength) {
    tutorialRadialBlurStrength_ = strength;
    tutorialRadialBlurTimer_ = 0.4f;
    PostProcessManager::GetInstance()->SetRadialBlurParams(0.5f, 0.5f, tutorialRadialBlurStrength_, 12);
  };
  ctx.triggerJammingNoise = [this](float duration) {
    tutorialRandomNoiseTimer_ = duration;
    PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeRandom);
    PostProcessManager::GetInstance()->SetRandomParams(0.7f);
  };

  for (auto& tb : targetBoards_) {
    TutorialController::TargetView view;
    view.object = tb.object_.get();
    view.basePosition = tb.basePosition_;
    view.aabbSize = tb.aabbSize_;
    view.hp = &tb.hp_;
    view.maxHp = &tb.maxHp_;
    view.preventAutoRise = &tb.preventAutoRise_;
    view.isElite = &tb.isElite_;
    view.isInvincible = &tb.isInvincible_;
    view.canBeShot = [&tb]() {
      return tb.state_ && tb.state_->CanBeShot();
    };
    view.isDown = [&tb]() {
      return tb.state_ && !tb.state_->CanBeShot() && tb.fallAngle_ >= std::numbers::pi_v<float> * 0.49f;
    };
    view.forceFall = [&tb]() {
      if (tb.state_ && tb.state_->CanBeShot()) {
        tb.state_->OnShot(tb);
      } else {
        tb.ChangeState(std::make_unique<DownTargetState>());
        tb.fallAngle_ = std::numbers::pi_v<float> * 0.5f;
      }
    };
    view.forceRise = [&tb]() {
      tb.damageBarRatio_ = 1.0f;
      tb.isHpGaugeVisible_ = false;
      if (!tb.state_ || !tb.state_->CanBeShot()) {
        tb.ChangeState(std::make_unique<RisingTargetState>());
      }
    };
    view.setColor = [&tb](const Vector4& col) {
      tb.color_ = col;
      if (tb.object_) {
        tb.object_->SetColor(col);
      }
    };
    ctx.targets.push_back(std::move(view));
  }

  return ctx;
}

void TitleScene::UpdateTutorialTargetHpGauges() {
  if (!camera_) return;
  const Matrix4x4& vp = camera_->GetViewProjectionMatrix();
  const Vector3& camPos = camera_->GetTranslate();
  const Vector3& camRot = camera_->GetRotate();
  Vector3 camForward = {
      std::cos(camRot.x) * std::sin(camRot.y),
      -std::sin(camRot.x),
      std::cos(camRot.x) * std::cos(camRot.y)
  };
  const float clientWidth = static_cast<float>(Win32Window::kClientWidth);
  const float clientHeight = static_cast<float>(Win32Window::kClientHeight);

  for (auto& target : targetBoards_) {
    target.isHpGaugeVisible_ = false;
    if (!target.object_ || !target.state_ || !target.state_->CanBeShot()) {
      continue;
    }
    if (target.maxHp_ <= 1 || target.hp_ <= 0 || target.hp_ >= target.maxHp_) {
      target.damageBarRatio_ = 1.0f;
      continue;
    }

    Vector3 headWorldPos = Add(target.object_->GetTranslate(), {0.0f, 1.8f, 0.0f});
    Vector3 toHead = Subtract(headWorldPos, camPos);
    if (Dot(toHead, camForward) <= 0.1f) continue;

    Vector3 ndc = TransformPoint(headWorldPos, vp);
    if (ndc.z < 0.0f || ndc.z > 1.0f) continue;

    float screenX = (ndc.x * 0.5f + 0.5f) * clientWidth;
    float screenY = (1.0f - (ndc.y * 0.5f + 0.5f)) * clientHeight;

    float targetRatio = (std::max)(0.0f, static_cast<float>(target.hp_) / static_cast<float>(target.maxHp_));
    if (target.damageBarRatio_ > targetRatio) {
      target.damageBarRatio_ -= (target.damageBarRatio_ - targetRatio) * 0.10f;
      if (target.damageBarRatio_ - targetRatio < 0.005f) {
        target.damageBarRatio_ = targetRatio;
      }
    } else {
      target.damageBarRatio_ = targetRatio;
    }

    const float kBarFullWidth = 74.0f;
    const float kBarHeight = 8.0f;
    float barLeftX = screenX - kBarFullWidth * 0.5f;

    if (target.hpBgSprite_) {
      target.hpBgSprite_->SetTranslate({barLeftX, screenY});
      target.hpBgSprite_->SetScale({kBarFullWidth, kBarHeight});
      target.hpBgSprite_->Update();
    }
    if (target.hpDamageSprite_) {
      target.hpDamageSprite_->SetTranslate({barLeftX, screenY});
      target.hpDamageSprite_->SetScale({kBarFullWidth * target.damageBarRatio_, kBarHeight});
      target.hpDamageSprite_->Update();
    }
    if (target.hpFillSprite_) {
      target.hpFillSprite_->SetTranslate({barLeftX, screenY});
      target.hpFillSprite_->SetScale({kBarFullWidth * targetRatio, kBarHeight});
      target.hpFillSprite_->SetColor(targetRatio <= 0.35f ? Vector4{1.0f, 0.35f, 0.1f, 1.0f} : Vector4{1.0f, 0.85f, 0.1f, 1.0f});
      target.hpFillSprite_->Update();
    }
    if (target.hpFrameSprite_) {
      target.hpFrameSprite_->SetTranslate({screenX, screenY});
      target.hpFrameSprite_->SetScale({84.0f, 16.0f});
      target.hpFrameSprite_->Update();
    }

    target.isHpGaugeVisible_ = true;
  }
}

void TitleScene::DrawTutorialTargetHpGauges() {
  for (const auto& target : targetBoards_) {
    if (!target.isHpGaugeVisible_) continue;
    if (target.hpBgSprite_) target.hpBgSprite_->Draw();
    if (target.hpDamageSprite_) target.hpDamageSprite_->Draw();
    if (target.hpFillSprite_) target.hpFillSprite_->Draw();
    if (target.hpFrameSprite_) target.hpFrameSprite_->Draw();
  }
}

void TitleScene::EmitTutorialEnvironmentHit(const Vector3& rayOrigin, const Vector3& rayDir) {
  if (!tutorialEffectManager_) return;

  float closestT = (std::numeric_limits<float>::max)();
  float t = 0.0f;

  // 1. 的側カバーとの交差判定
  for (const auto& cover : targetCovers_) {
    if (!cover.object_) continue;
    AABB box = MakeAABB(cover.position_, cover.aabbSize_);
    if (IntersectRayAABB(rayOrigin, rayDir, box, t) && t > 0.0f && t < closestT) {
      closestT = t;
    }
  }

  // 2. スタート看板との交差判定（立っている時・倒れている時両方）
  if (startBoardObject_) {
    Vector3 pos = startBoardObject_->GetTranslate();
    AABB box{};
    if (startBoardObjectSettings_.state_ == StartBoardState::Standing) {
      Vector3 center = pos;
      center.y += startBoardObjectSettings_.aabbSize_.y * 0.5f + 0.75f;
      box = MakeAABB(center, startBoardObjectSettings_.aabbSize_);
    } else {
      Vector3 center = pos;
      center.y += 0.15f;
      center.z += 1.5f;
      box = MakeAABB(center, { startBoardObjectSettings_.aabbSize_.x, startBoardObjectSettings_.aabbSize_.z, startBoardObjectSettings_.aabbSize_.y });
    }
    if (IntersectRayAABB(rayOrigin, rayDir, box, t) && t > 0.0f && t < closestT) {
      closestT = t;
    }
  }

  // 3. チュートリアル看板との交差判定（立っている時・倒れている時両方）
  if (tutorialBoardObject_) {
    Vector3 pos = tutorialBoardObject_->GetTranslate();
    Vector3 s = tutorialBoardSettings_.scale_;
    AABB box{};
    if (tutorialBoardSettings_.state_ == StartBoardState::Standing) {
      Vector3 scaledSize = {
          tutorialBoardSettings_.baseAabbSize_.x * s.x,
          tutorialBoardSettings_.baseAabbSize_.y * s.y,
          tutorialBoardSettings_.baseAabbSize_.z * s.z
      };
      Vector3 center = pos;
      center.y += scaledSize.y * 0.5f + 0.75f * s.y;
      box = MakeAABB(center, scaledSize);
    } else {
      Vector3 scaledSize = {
          tutorialBoardSettings_.baseAabbSize_.x * s.x,
          tutorialBoardSettings_.baseAabbSize_.z * s.z,
          tutorialBoardSettings_.baseAabbSize_.y * s.y
      };
      Vector3 center = pos;
      center.y += 0.15f * s.y;
      center.z += 1.5f * s.z;
      box = MakeAABB(center, scaledSize);
    }
    if (IntersectRayAABB(rayOrigin, rayDir, box, t) && t > 0.0f && t < closestT) {
      closestT = t;
    }
  }

  // 4. 奥の壁との交差判定 (Z = backWallPos.z)
  if (rayDir.z > 1e-5f) {
    float wallZ = backWallObjectSettings_.position_.z;
    float wallT = (wallZ - rayOrigin.z) / rayDir.z;
    if (wallT > 0.0f && wallT < closestT) {
      closestT = wallT;
    }
  }

  // 5. 床との交差判定 (Y = 0.0f)
  if (rayDir.y < -1e-5f) {
    float floorY = floorObjectSettings_.position_.y;
    float floorT = (floorY - rayOrigin.y) / rayDir.y;
    if (floorT > 0.0f && floorT < closestT) {
      closestT = floorT;
    }
  }

  if (closestT < (std::numeric_limits<float>::max)()) {
    // 面の手前側に少しオフセットして埋まりを防ぐ
    float offsetT = (std::max)(0.1f, closestT - 0.1f);
    Vector3 hitPos = Add(rayOrigin, Multiply(offsetT, rayDir));
    tutorialEffectManager_->EmitPlayerHit(hitPos);
  }
}

void TitleScene::UpdateTutorialEffects() {
  // カメラシェイク
  if (tutorialCameraShakeTimer_ > 0.0f) {
    tutorialCameraShakeTimer_ -= ApplicationConfig::kDeltaTime;
    if (tutorialCameraShakeTimer_ < 0.0f) tutorialCameraShakeTimer_ = 0.0f;
    float progress = (tutorialCameraShakeDuration_ > 0.0f) ? (tutorialCameraShakeTimer_ / tutorialCameraShakeDuration_) : 0.0f;
    float amp = tutorialCameraShakeIntensity_ * progress;
    float shakeX = (static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f) * amp;
    float shakeY = (static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f) * amp;
    Vector3 camPos = cameraSettings_.translate;
    camPos.x += shakeX;
    camPos.y += coverYOffset_ + shakeY;
    camera_->SetTranslate(camPos);
  }

  // グレースケール減衰
  if (tutorialDamageGrayscale_ > 0.0f) {
    tutorialDamageGrayscale_ -= 0.02f;
    if (tutorialDamageGrayscale_ <= 0.0f) {
      tutorialDamageGrayscale_ = 0.0f;
      if (tutorialRadialBlurTimer_ <= 0.0f && tutorialRandomNoiseTimer_ <= 0.0f) {
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeCopy);
      }
    }
  }
  PostProcessManager::GetInstance()->SetStrength(tutorialDamageGrayscale_);

  // ラジアルブラー減衰
  if (tutorialRadialBlurTimer_ > 0.0f) {
    tutorialRadialBlurTimer_ -= ApplicationConfig::kDeltaTime;
    if (tutorialRadialBlurTimer_ <= 0.0f) {
      tutorialRadialBlurTimer_ = 0.0f;
      if (tutorialRandomNoiseTimer_ > 0.0f) {
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeRandom);
      } else if (tutorialDamageGrayscale_ > 0.0f) {
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeGrayscale);
      } else {
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeCopy);
      }
    } else {
      PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeRadialBlur);
      float t = tutorialRadialBlurTimer_ / 0.4f;
      PostProcessManager::GetInstance()->SetRadialBlurParams(0.5f, 0.5f, tutorialRadialBlurStrength_ * (t * t), 12);
    }
  }

  // ジャミングノイズ減衰
  if (tutorialRandomNoiseTimer_ > 0.0f) {
    tutorialRandomNoiseTimer_ -= ApplicationConfig::kDeltaTime;
    if (tutorialRandomNoiseTimer_ <= 0.0f) {
      tutorialRandomNoiseTimer_ = 0.0f;
      if (tutorialDamageGrayscale_ > 0.0f) {
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeGrayscale);
      } else {
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeCopy);
      }
    } else if (tutorialRadialBlurTimer_ <= 0.0f) {
      PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeRandom);
      float t = std::clamp(tutorialRandomNoiseTimer_ / 2.5f, 0.0f, 1.0f);
      PostProcessManager::GetInstance()->SetRandomParams(0.7f * (t * t));
    }
  }
}

void TitleScene::UpdateEnemyShooting() {
  shootTimer_ += ApplicationConfig::kDeltaTime;
  if (shootTimer_ < kShootInterval) { return; }

  // 的が存在しない場合は処理しない
  if (targetBoards_.empty()) { return; }

  // 撃てるかどうかの判定用ラムダ式
  auto canShoot = [&](int idx) {
    if (idx < 0 || idx >= (int)targetBoards_.size()) { return false; }
    // 1. 立っていること
    if (!targetBoards_[idx].state_ || !targetBoards_[idx].state_->CanBeShot()) { return false; }
    // 2. 一番左の敵はカバーに隠れていないこと
    if (idx == 0 && IsTargetHiddenByCover(0)) { return false; }
    return true;
  };

  // 次に撃つ予定の的をチェック
  int targetIdx = nextShootTargetIndex_;
  nextShootTargetIndex_ = (nextShootTargetIndex_ + 1) % targetBoards_.size(); // 次回は逆側
  // 狙う側の的が倒れている場合、もう片方が立っていればそちらに変更
  if (!canShoot(targetIdx)) {
    // 他に撃てる敵を探す
    int foundIdx = -1;
    for (int i = 1; i < (int)targetBoards_.size(); ++i) {
      int candidate = (targetIdx + i) % targetBoards_.size();
      if (canShoot(candidate)) {
        foundIdx = candidate;
        break;
      }
    }
    if (foundIdx == -1) {
      return; // 誰も撃てる状態でないなら今回は発射スキップ
    }
    targetIdx = foundIdx;
  }

  shootTimer_ = 0.0f;

  // 発射位置（的の中心左上から少し前）
  Vector3 spawnPos = targetBoards_[targetIdx].object_->GetTranslate();
  spawnPos += kShootOffset;
  // プレイヤー（カメラ）へ向かう方向ベクトル
  Vector3 playerPos = cameraSettings_.translate;
  Vector3 dir = Normalize(Subtract(playerPos, spawnPos));
  Vector3 velocity = Multiply(kEnemyBulletSpeed, dir);
  // 弾を生成して追加
  auto projectile = EnemyProjectile::Create(EnemyProjectile::Type::Normal, spawnPos, velocity);
  projectiles_.push_back(std::move(projectile));
}

void TitleScene::UpdateProjectiles() {
  Vector3 playerPos = cameraSettings_.translate;
  bool hasApproachingBullet = false;
  for (auto &p : projectiles_) {
    if (p->IsDead()) { continue; }
    // 弾の更新（移動処理）
    p->Update();
    p->Update(0, camera_.get());
    Vector3 bulletPos = p->GetPosition();
    float distToPlayer = Length(Subtract(playerPos, bulletPos));
    // 1. 自動カバー判定: 弾が一定距離まで近づいたら自動カバー発動
    if (distToPlayer <= kAutoCoverDistance && bulletPos.z > playerPos.z) {
      hasApproachingBullet = true;
    }
    // 2. 弾の消滅判定: プレイヤーの手前・遮蔽物を通過（または通り過ぎた）
    // カメラの少し手前（z <= playerPos.z + 0.3f）に達したら着弾・通過とみなして消す
    if (bulletPos.z <= playerPos.z + 0.3f) {
      p->Kill(); // 弾を消滅フラグへ
    }
  }
  // 迫ってくる弾が1つでもあればカバー維持、無くなれば自動カバー解除
  isAutoCovering_ = hasApproachingBullet;
  // 3. 死んだ弾をメモリから削除（クリーンアップ）
  projectiles_.erase(
      std::remove_if(projectiles_.begin(), projectiles_.end(),
                     [](const std::unique_ptr<EnemyProjectile> &p) {
                       return p->IsDead();
                     }),
      projectiles_.end());
}

void TitleScene::UpdateIntroBlink() {
    introTimer_ += ApplicationConfig::kDeltaTime;

    // クリックやキー入力でスキップ
    if (Input::GetInstance()->IsKeyTriggered(DIK_SPACE) ||
        Input::GetInstance()->IsKeyTriggered(DIK_RETURN) ||
        Input::GetInstance()->IsMouseButtonTriggered(0)) {
        introTimer_ = kIntroBlinkDuration;
    }

    if (introTimer_ >= kIntroBlinkDuration) {
        introTimer_ = 0.0f;
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeCopy);
        ChangePhaseState(std::make_unique<MainPhaseState>());
        return;
    }

    // 瞬き（まばたき）明転演出の更新 (0.0s ～ kIntroBlinkDuration)
    const float kHalfPI = std::numbers::pi_v<float> / 2.0f;
    float t = introTimer_ / kIntroBlinkDuration; // 0.0 -> 1.0
    float openness = 0.0f; // 0.0(完全暗転) -> 1.0(完全全開)

    if (t < 0.35f) {
        // 第1段階: うっすら目を開ける (0.0 -> 0.45)
        float p = t / 0.35f;
        openness = 0.45f * std::sin(p * kHalfPI);
    } else if (t < 0.55f) {
        // 第2段階: まばたきで一旦閉じかける (0.45 -> 0.15)
        float p = (t - 0.35f) / 0.20f;
        openness = 0.45f + (0.15f - 0.45f) * std::sin(p * kHalfPI);
    } else {
        // 第3段階: パッと大きく目を見開く (0.15 -> 1.0)
        float p = (t - 0.55f) / 0.45f;
        float eased = 1.0f - (1.0f - p) * (1.0f - p); // easeOutQuad
        openness = 0.15f + (1.0f - 0.15f) * eased;
    }

    // ビネットパラメータの適用
    float scale = 16.0f * openness;
    float exponent = 5.0f + (0.8f - 5.0f) * openness;
    PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeVignette);
    PostProcessManager::GetInstance()->SetVignetteParams(scale, exponent);
}

void TitleScene::StartTransitionOut() {
    if (phaseState_ && phaseState_->IsTransitionOut()) {
        return; // 既に演出中なら何もしない
    }
    ChangePhaseState(std::make_unique<TransitionOutPhaseState>());
}

void TitleScene::UpdateTransitionOut(){
    transitionTimer_ += ApplicationConfig::kDeltaTime;

    // 各オブジェクトのディゾルブ制御
    float uiThreshold = std::clamp(transitionTimer_ / 0.5f, 0.0f, 1.0f);
    if (titleTextSprite_) {
        titleTextSprite_->SetDissolveParams(1, uiThreshold, 0.05f, kTransitionEdgeColor);
    }
    if (controlSprite_) {
        controlSprite_->SetDissolveParams(1, uiThreshold, 0.05f, kTransitionEdgeColor);
    }
    if (crosshairSprite_) {
        crosshairSprite_->SetDissolveParams(1, uiThreshold, 0.05f, kTransitionEdgeColor);
    }

    // ビネット暗転演出（床の解体開始に合わせて暗転を開始し、退場完了時に完全ブラックアウト）
    if (transitionTimer_ >= vignetteTransition_.startTime) {
        float vt = std::clamp((transitionTimer_ - vignetteTransition_.startTime) / vignetteTransition_.duration, 0.0f, 1.0f);
        // イージング（easeInQuadで終盤にかけて急速にブラックアウト）
        float easedT = vt * vt;
        float scale = 16.0f * (1.0f - easedT);
        float exponent = 0.8f + (5.0f - 0.8f) * easedT;
        PostProcessManager::GetInstance()->SetMode(PostProcessManager::kModeVignette);
        PostProcessManager::GetInstance()->SetVignetteParams(scale, exponent);
    }

    // シューティングシーン遷移
    if (transitionTimer_ >= kTransitionOutDuration) {
        SceneManager::GetInstance()->ChangeScene("SHOOTING");
    }
}

void TitleScene::UpdateSpotLight() {
  SpotLight spot{};
  spot.color = spotLightSettings_.color;
  spot.position = spotLightSettings_.position;
  spot.direction = (Length(spotLightSettings_.direction) > 0.0001f)
                       ? Normalize(spotLightSettings_.direction)
                       : Vector3{0.0f, 1.0f, 0.0f};
  // スタート看板が起きている間のみ点灯する
  spot.intensity = (startBoardObjectSettings_.state_ == StartBoardState::Standing)
                       ? spotLightSettings_.intensity
                       : 0.0f;
  spot.distance = spotLightSettings_.distance;
  spot.decay = spotLightSettings_.decay;
  const float degToRad = std::numbers::pi_v<float> / 180.0f;
  spot.cosAngle = std::cos(spotLightSettings_.angleDeg * degToRad);
  spot.cosFalloffStart = std::cos(spotLightSettings_.falloffStartDeg * degToRad);
  LightManager::GetInstance()->SetSpotLightData(spot);
}

void TitleScene::UpdateGameCamera() {
#ifdef USE_IMGUI
  if (Input::GetInstance()->IsKeyTriggered(DIK_F1)) {
    useDebugCamera_ = !useDebugCamera_;
  }
#endif

  if (useDebugCamera_) {
    debugCamera_.Update();
    camera_->SetRotate(debugCamera_.GetRotation());
    camera_->SetTranslate(debugCamera_.GetTranslate());
  }
  camera_->Update();
}

#ifdef USE_IMGUI
void TitleScene::UpdateImGui() {
  // シーンの表示
  ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_Once);
  ImGui::Begin("Scene");
  ImGui::Text("Title Scene");
  ImGui::Text("Press ENTER or SPACE to start");
  if (ImGui::Button("Start Shooting")) {
      StartTransitionOut();
  }
  if (!isTutorialUiActive_ && ImGui::Button("Start Tutorial")) {
      tutorialBoardSettings_.state_ = StartBoardState::Falling;
      ChangePhaseState(std::make_unique<EnteringTutorialPhaseState>());
  }
  if (isTutorialUiActive_ && tutorialController_) {
      ImGui::Separator();
      ImGui::Text("Tutorial Step: %s", tutorialController_->GetStepName());
      if (ImGui::Button("Skip Tutorial Step")) {
          auto ctx = BuildTutorialContext();
          tutorialController_->ForceAdvanceStep(ctx);
      }
      ImGui::SameLine();
      if (ImGui::Button("Exit Tutorial")) {
          ChangePhaseState(std::make_unique<ExitingTutorialPhaseState>());
      }
  }
  ImGui::End();

  // 各種
  ImGui::SetNextWindowPos(ImVec2(1000, 10), ImGuiCond_Once);
  ImGui::Begin("Settings");

  // カメラ
  if (ImGui::TreeNode("Camera")) {
    ImGui::DragFloat3("Position", &cameraSettings_.translate.x, 0.1f);
    ImGui::DragFloat3("Rotation", &cameraSettings_.rotate.x, 0.1f);
    ImGui::DragFloat("FOV Y", &cameraSettings_.fovY, 1.0f, 1.0f, 179.0f);
    if (ImGui::Button("Update Camera")) {
      isUpdateCameraSettings_ = !isUpdateCameraSettings_;
    }
    if (isUpdateCameraSettings_) {
      ImGui::Text("Camera Settings Updated");
      camera_->SetTranslate(cameraSettings_.translate);
      camera_->SetRotate(cameraSettings_.rotate);
      camera_->SetFovY(cameraSettings_.fovY * (std::numbers::pi_v<float> / 180.0f));
    } else {
      ImGui::Text("Camera Settings Not Updated");
    }

    ImGui::TreePop();
  }

  // ディレクションライト
  if (ImGui::TreeNode("Directional Light")) {
    bool changed = false;
    changed |= ImGui::ColorEdit4("Color", &directionalLightSettings_.color.x);
    changed |= ImGui::DragFloat3("Direction", &directionalLightSettings_.direction.x, 0.01f, -1.0f, 1.0f);
    changed |= ImGui::DragFloat("Intensity", &directionalLightSettings_.intensity, 0.05f, 0.0f, 10.0f);
    if (ImGui::Button("Normalize Direction")) {
      Vector3 dir = directionalLightSettings_.direction;
      if (Length(dir) > 0.0001f) {
        directionalLightSettings_.direction = Normalize(dir);
        changed = true;
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Default")) {
      DirectionalLightSettings defaultSettings{};
      directionalLightSettings_ = defaultSettings;
      changed = true;
    }
    if (changed) {
      auto* lightMgr = LightManager::GetInstance();
      lightMgr->SetDirectionalLightColor(directionalLightSettings_.color);
      Vector3 dir = directionalLightSettings_.direction;
      if (Length(dir) > 0.0001f) {
        lightMgr->SetDirectionalLightDirection(Normalize(dir));
      }
      lightMgr->SetDirectionalLightIntensity(directionalLightSettings_.intensity);
    }
    ImGui::TreePop();
  }

  // スポットライト
  if (ImGui::TreeNode("Spot Light")) {
    ImGui::ColorEdit4("Color##Spot", &spotLightSettings_.color.x);
    ImGui::DragFloat3("Position##Spot", &spotLightSettings_.position.x, 0.1f);
    ImGui::DragFloat3("Direction##Spot", &spotLightSettings_.direction.x, 0.02f, -1.0f, 1.0f);
    ImGui::DragFloat("Intensity##Spot", &spotLightSettings_.intensity, 0.1f, 0.0f, 20.0f);
    ImGui::DragFloat("Distance##Spot", &spotLightSettings_.distance, 0.2f, 0.1f, 50.0f);
    ImGui::DragFloat("Decay##Spot", &spotLightSettings_.decay, 0.05f, 0.1f, 10.0f);
    ImGui::DragFloat("Angle (deg)##Spot", &spotLightSettings_.angleDeg, 0.5f, 1.0f, 89.0f);
    ImGui::DragFloat("Falloff Start (deg)##Spot", &spotLightSettings_.falloffStartDeg, 0.5f, 0.0f, 88.0f);
    if (spotLightSettings_.falloffStartDeg >= spotLightSettings_.angleDeg) {
      spotLightSettings_.falloffStartDeg = spotLightSettings_.angleDeg - 0.5f;
    }
    if (ImGui::Button("Normalize Direction##Spot")) {
      Vector3 dir = spotLightSettings_.direction;
      if (Length(dir) > 0.0001f) {
        spotLightSettings_.direction = Normalize(dir);
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Default##Spot")) {
      spotLightSettings_ = SpotLightSettings{};
    }
    ImGui::TreePop();
  }

  // オブジェクト
  if (ImGui::TreeNode("Objects")) {
    // オブジェクトの設定
    if (ImGui::TreeNode("Floor Object")) {
      ImGui::DragFloat3("Position", &floorObjectSettings_.position_.x, 0.1f);
      ImGui::DragFloat3("Scale", &floorObjectSettings_.scale_.x, 0.1f);
      Vector2 uvScale = floorObject_->GetUvScale();
      ImGui::DragFloat2("UV Scale", &uvScale.x, 0.1f);
      if (floorObject_) {
        floorObject_->SetTranslate(floorObjectSettings_.position_);
        floorObject_->SetScale(floorObjectSettings_.scale_);
        floorObject_->SetUvScale(uvScale);
      }

      ImGui::TreePop();
    }
    if (ImGui::TreeNode("Back Wall Object")) {
      ImGui::DragFloat3("Position", &backWallObjectSettings_.position_.x, 0.1f);
      ImGui::DragFloat3("Scale", &backWallObjectSettings_.scale_.x, 0.1f);
      Vector2 uvScale = backWallObject_->GetUvScale();
      ImGui::DragFloat2("UV Scale", &uvScale.x, 0.1f);
      if (backWallObject_) {
        backWallObject_->SetTranslate(backWallObjectSettings_.position_);
        backWallObject_->SetScale(backWallObjectSettings_.scale_);
        backWallObject_->SetUvScale(uvScale);
      }

      ImGui::TreePop();
    }
    if (ImGui::TreeNode("Backdrop Wall (Transition Cover)")) {
      bool changed = false;
      if (ImGui::DragFloat3("Position", &backdropWallSettings_.position_.x, 0.1f)) {
        changed = true;
      }
      if (ImGui::DragFloat3("Scale", &backdropWallSettings_.scale_.x, 0.1f)) {
        changed = true;
      }
      if (ImGui::ColorEdit4("Color", &backdropWallSettings_.color_.x)) {
        changed = true;
      }
      if (changed && backdropWallObject_) {
        backdropWallObject_->SetTranslate(backdropWallSettings_.position_);
        backdropWallObject_->SetScale(backdropWallSettings_.scale_);
        backdropWallObject_->SetColor(backdropWallSettings_.color_);
      }

      ImGui::TreePop();
    }
    if (ImGui::TreeNode("Player Cover Object")) {
      ImGui::DragFloat3("Position", &playerCoverObjectSettings_.position_.x, 0.1f);
      Vector2 uvScale = playerCoverObject_->GetUvScale();
      ImGui::DragFloat2("UV Scale", &uvScale.x, 0.1f);
      if (playerCoverObject_) {
        playerCoverObject_->SetTranslate(playerCoverObjectSettings_.position_);
        playerCoverObject_->SetUvScale(uvScale);
      }

      ImGui::TreePop();
    }
    if (ImGui::TreeNode("Tutorial Board Object")) {
      bool changed = false;
      changed |= ImGui::DragFloat3("Position", &tutorialBoardSettings_.position_.x, 0.05f);
      changed |= ImGui::DragFloat3("Rotation", &tutorialBoardSettings_.rotation_.x, 0.05f);
      changed |= ImGui::DragFloat3("Scale", &tutorialBoardSettings_.scale_.x, 0.02f, 0.05f, 2.0f);
      if (changed && tutorialBoardObject_) {
        tutorialBoardObject_->SetTranslate(tutorialBoardSettings_.position_);
        Vector3 rot = tutorialBoardSettings_.rotation_;
        rot.x += tutorialBoardSettings_.fallAngle_;
        tutorialBoardObject_->SetRotation(rot);
        tutorialBoardObject_->SetScale(tutorialBoardSettings_.scale_);
      }
      ImGui::TreePop();
    }
    if (ImGui::TreeNode("Target Cover Object")) {
      for (int i = 0; i < targetCovers_.size(); ++i) {
        std::string label = "Target Cover " + std::to_string(i);
        if (ImGui::TreeNode(label.c_str())) {
          ImGui::DragFloat3("Position", &targetCovers_[i].position_.x, 0.1f);
          Vector2 uvScale = targetCovers_[i].object_->GetUvScale();
          ImGui::DragFloat2("UV Scale", &uvScale.x, 0.1f);
          if (targetCovers_[i].object_) {
            targetCovers_[i].object_->SetTranslate(targetCovers_[i].position_);
            targetCovers_[i].object_->SetUvScale(uvScale);
          }
          ImGui::TreePop();
        }
      }

      ImGui::TreePop();
    }
    ImGui::TreePop();
  }

  // スプライト
  if (ImGui::TreeNode("Sprites")) {
    if (ImGui::TreeNode("Title Text Sprite")) {
      if (ImGui::DragFloat2("Position", &titleTextSpriteSettings_.translate_.x, 1.0f)) {
        titleTextSprite_->SetTranslate(titleTextSpriteSettings_.translate_);
      }
      if (ImGui::DragFloat2("Scale", &titleTextSpriteSettings_.scale_.x, 1.0f)) {
        titleTextSprite_->SetScale(titleTextSpriteSettings_.scale_);
      }
      ImGui::TreePop();
    }
    if (ImGui::TreeNode("Control Sprite")) {
      if (ImGui::DragFloat2("Position", &controlSpriteSettings_.translate_.x, 1.0f)) {
        controlSprite_->SetTranslate(controlSpriteSettings_.translate_);
      }
      if (ImGui::DragFloat2("Scale", &controlSpriteSettings_.scale_.x, 1.0f)) {
        controlSprite_->SetScale(controlSpriteSettings_.scale_);
      }
      ImGui::TreePop();
    }
    if (ImGui::TreeNode("Tutorial Text Sprite")) {
      ImGui::DragFloat2("Position", &tutorialTextSpriteSettings_.translate_.x, 1.0f);
      ImGui::DragFloat2("Scale", &tutorialTextSpriteSettings_.scale_.x, 1.0f);
      ImGui::TreePop();
    }
    ImGui::TreePop();
  }

  ImGui::End();
}
#endif

bool TitleScene::IntersectRayAABB(const Vector3 &rayOrigin,
                                  const Vector3 &rayDir, const AABB &aabb,
                                  float &outT) {
  float tmin = 0.0f;
  float tmax = (std::numeric_limits<float>::max)();
  auto checkAxis = [&](float origin, float dir, float minVal, float maxVal) {
    if (std::abs(dir) < 1e-6f) {
      return (origin >= minVal && origin <= maxVal);
    }
    float invD = 1.0f / dir;
    float t1 = (minVal - origin) * invD;
    float t2 = (maxVal - origin) * invD;
    if (t1 > t2) {
      std::swap(t1, t2);
    }
    tmin = (std::max)(tmin, t1);
    tmax = (std::min)(tmax, t2);
    return tmin <= tmax;
  };
  if (!checkAxis(rayOrigin.x, rayDir.x, aabb.min.x, aabb.max.x)) { return false; }
  if (!checkAxis(rayOrigin.y, rayDir.y, aabb.min.y, aabb.max.y)) { return false; }
  if (!checkAxis(rayOrigin.z, rayDir.z, aabb.min.z, aabb.max.z)) { return false; }
  outT = tmin;
  return true;
}

bool TitleScene::IsTargetHiddenByCover(int targetIdx) {
  // 一番左の敵（インデックス0）の判定
  if (targetIdx == 0) {
    if (targetBoards_.empty() || targetCovers_.empty()) { return false; }
    float enemyX = targetBoards_[0].object_->GetTranslate().x;
    float coverX = targetCovers_[0].position_.x; // -7.5f
    // 縦長カバーの半幅(0.5m)を考慮し、中心のズレが 0.6m 以内なら「隠れている」と判定
    const float kCoverBlockWidth = 0.6f;
    if (std::abs(enemyX - coverX) < kCoverBlockWidth) {
      return true; // カバーの陰に隠れている
    }
  }
  return false; // 露出している
}

AABB TitleScene::MakeAABB(const Vector3 &center, const Vector3 &size) {
  Vector3 half = Multiply(0.5f, size);
  return {Subtract(center, half), Add(center, half)};
}

void TitleScene::DrawObjectWithTransition(Object3d *obj, float startTime, float duration) {
    if (!obj) return;
    // 1. 通常フェーズ、またはまだこのオブジェクトの解体開始時間に達していない場合
    if (!phaseState_ || !phaseState_->IsTransitionOut() || transitionTimer_ <= startTime) {
        obj->SetDissolveParams(0, 0.0f, 0.05f, kTransitionEdgeColor);
        obj->Draw();
        return;
    }
    // 2. すでに解体完了時間を過ぎている場合は何も描画しない（完全消滅）
    if (transitionTimer_ >= startTime + duration) {
        return;
    }
    // 3. 解体進行中：このオブジェクト単体の進行度 p (0.0f ～ 1.0f) を算出
    float p = (transitionTimer_ - startTime) / duration;
    if (p < 0.45f) {
        // 【第1段階 (0.0 ～ 0.45)：外装の剥離（ソリッド＋ワイヤーフレーム重ね描き）】
        float solidThreshold = p / 0.45f; // 0.0 -> 1.0
        obj->SetDissolveParams(1, solidThreshold, 0.05f, kTransitionEdgeColor);
        obj->Draw(); // パス1: 削れていくソリッドを描画
        // パス2: 削れた穴から見える無傷のワイヤーフレーム（閾値0.0f）を重ね描き
        Object3dCommon::GetInstance()->SetCommonDrawSettings(
            static_cast<BlendState>(currentBlendMode_), true);
        obj->DrawWireframe(0.0f, kWireframeColor);
        Object3dCommon::GetInstance()->SetCommonDrawSettings(
            static_cast<BlendState>(currentBlendMode_), false);
    } else if (p < 0.60f) {
        // 【第2段階 (0.45 ～ 0.60)：骨格の維持（ワイヤーフレーム単独）】
        Object3dCommon::GetInstance()->SetCommonDrawSettings(
            static_cast<BlendState>(currentBlendMode_), true);
        obj->DrawWireframe(0.0f, kWireframeColor);
        Object3dCommon::GetInstance()->SetCommonDrawSettings(
            static_cast<BlendState>(currentBlendMode_), false);
    } else {
        // 【第3段階 (0.60 ～ 1.00)：骨格の消滅（ワイヤーフレームのディゾルブ）】
        float wireThreshold = (p - 0.60f) / 0.40f; // 0.0 -> 1.0
        Object3dCommon::GetInstance()->SetCommonDrawSettings(
            static_cast<BlendState>(currentBlendMode_), true);
        obj->DrawWireframe(wireThreshold, kWireframeColor);
        Object3dCommon::GetInstance()->SetCommonDrawSettings(
            static_cast<BlendState>(currentBlendMode_), false);
    }
}
