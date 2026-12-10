#include "ShootingPlayerController.h"
#include "ApplicationConfig.h"
#include "Camera.h"
#include "Config/JsonConfig.h"
#include "Input.h"
#include "MathUtils.h"
#include "MatrixGenerators.h"
#include "ShootingEffectManager.h"
#include "TextureManager.h"
#include <algorithm>
#include <array>
#include <cmath>

#ifdef USE_IMGUI
#include "Config/ImGuiConfigToolbar.h"
#include "imgui.h"
#endif // USE_IMGUI

using namespace MathUtils;
using namespace MathGenerators;

namespace {
struct WeaponSpec {
    ShootingPlayerController::WeaponType type;
    const char* name;
    int maxAmmo;
    int initialAmmo;
    float fireInterval;
    bool holdToFire;
    bool usePrimaryAmmoUi;
    float ammoUiBaseX;
    float ammoUiStepX;
    Vector4 ammoUiColor;
};

constexpr std::array<WeaponSpec, 2> kWeaponSpecs = {{
    {
        ShootingPlayerController::WeaponType::Handgun,
        "Handgun",
        ShootingPlayerController::kMaxAmmo,
        ShootingPlayerController::kMaxAmmo,
        ShootingPlayerController::kHandgunFireInterval,
        false,
        true,
        202.0f,
        20.0f,
        { 183.0f / 255.0f, 132.0f / 255.0f, 48.0f / 255.0f, 1.0f }
    },
    {
        ShootingPlayerController::WeaponType::MachineGun,
        "MachineGun",
        ShootingPlayerController::kMaxMachineGunAmmo,
        0,
        ShootingPlayerController::kMachineGunFireInterval,
        true,
        false,
        218.0f,
        3.0f,
        { 1.0f, 0.65f, 0.15f, 1.0f }
    }
}};

const WeaponSpec& FindWeaponSpec(ShootingPlayerController::WeaponType type) {
    for (const auto& spec : kWeaponSpecs) {
        if (spec.type == type) {
            return spec;
        }
    }
    return kWeaponSpecs[0];
}
} // namespace

class ShootingPlayerController::DataDrivenWeapon final : public ShootingPlayerController::IWeapon {
public:
    explicit DataDrivenWeapon(const WeaponSpec& spec)
        : spec_(spec), ammo_(spec.initialAmmo) {}

    WeaponType GetType() const override { return spec_.type; }
    const char* GetName() const override { return spec_.name; }
    int GetAmmo() const override { return ammo_; }
    int GetMaxAmmo() const override { return spec_.maxAmmo; }
    void SetAmmo(int ammo) override { ammo_ = std::clamp(ammo, 0, spec_.maxAmmo); }
    void AddAmmo(int amount) override { ammo_ = std::clamp(ammo_ + amount, 0, spec_.maxAmmo); }
    float GetFireInterval() const override { return spec_.fireInterval; }

    bool WantsFireInput(bool isDemoMode, bool demoShootTriggered) const override {
        if (isDemoMode) {
            return demoShootTriggered;
        }
        return spec_.holdToFire
            ? Input::GetInstance()->IsMouseButtonDown(0)
            : Input::GetInstance()->IsMouseButtonTriggered(0);
    }

    bool TryConsumeShot(bool isInfiniteAmmo) override {
        if (ammo_ <= 0 && !isInfiniteAmmo) {
            return false;
        }
        if (!isInfiniteAmmo) {
            ammo_--;
        }
        return true;
    }

    void UpdateAmmoUI(const std::vector<std::unique_ptr<Sprite>>& ammoUnits,
                      std::vector<float>& currentX,
                      std::vector<float>& targetX,
                      const std::vector<std::unique_ptr<Sprite>>& mgAmmoUnits,
                      std::vector<float>& mgCurrentX,
                      std::vector<float>& mgTargetX) const override {
        const auto& activeUnits = spec_.usePrimaryAmmoUi ? ammoUnits : mgAmmoUnits;
        auto& activeCurrentX = spec_.usePrimaryAmmoUi ? currentX : mgCurrentX;
        auto& activeTargetX = spec_.usePrimaryAmmoUi ? targetX : mgTargetX;
        const auto& inactiveUnits = spec_.usePrimaryAmmoUi ? mgAmmoUnits : ammoUnits;

        const int maxCount = spec_.maxAmmo;
        for (int i = 0; i < maxCount; ++i) {
            if (i >= static_cast<int>(activeUnits.size()) || !activeUnits[i]) continue;
            if (i >= maxCount - ammo_) {
                activeTargetX[i] = spec_.ammoUiBaseX - (i - maxCount + ammo_) * spec_.ammoUiStepX;
                activeCurrentX[i] += (activeTargetX[i] - activeCurrentX[i]) * 0.15f;
                activeUnits[i]->SetTranslate({activeCurrentX[i], 648.0f});
                activeUnits[i]->SetColor(spec_.ammoUiColor);
            } else {
                activeUnits[i]->SetColor({0.0f, 0.0f, 0.0f, 0.0f});
            }
            activeUnits[i]->Update();
        }
        for (const auto& unit : inactiveUnits) {
            if (unit) {
                unit->SetColor({0.0f, 0.0f, 0.0f, 0.0f});
                unit->Update();
            }
        }
    }

    void DrawAmmoUI(const std::vector<std::unique_ptr<Sprite>>& ammoUnits,
                    const std::vector<std::unique_ptr<Sprite>>& mgAmmoUnits) const override {
        const auto& activeUnits = spec_.usePrimaryAmmoUi ? ammoUnits : mgAmmoUnits;
        for (int i = 0; i < spec_.maxAmmo; ++i) {
            if (i < static_cast<int>(activeUnits.size()) && activeUnits[i]) {
                activeUnits[i]->Draw();
            }
        }
    }

    const Vector2& GetCursorTargetPos(const Vector2& handgunPos,
                                      const Vector2& machineGunPos) const override {
        return spec_.usePrimaryAmmoUi ? handgunPos : machineGunPos;
    }

private:
    const WeaponSpec& spec_;
    int ammo_ = 0;
};

void ShootingPlayerController::SetCurrentWeapon(WeaponType weapon) {
    activeWeapon_ = (weapon == WeaponType::MachineGun) ? machineGunWeapon_.get() : handgunWeapon_.get();
}

void ShootingPlayerController::SetHandgunAmmo(int ammo) {
    if (handgunWeapon_) {
        handgunWeapon_->SetAmmo(ammo);
    }
}

void ShootingPlayerController::SetMachineGunAmmo(int ammo) {
    if (machineGunWeapon_) {
        machineGunWeapon_->SetAmmo(ammo);
    }
}

bool ShootingPlayerController::ConsumeReloadCompleted() {
    bool completed = reloadCompletedFlag_;
    reloadCompletedFlag_ = false;
    return completed;
}

void ShootingPlayerController::ApplyUiAlpha(float alpha) {
    float a = std::clamp(alpha, 0.0f, 1.0f);
    auto scaleAlpha = [a](Sprite* sprite) {
        if (!sprite) return;
        Vector4 col = sprite->GetColor();
        col.w *= a;
        sprite->SetColor(col);
    };
    if (ammoBg_) {
        ammoBg_->SetColor({0.2f, 0.2f, 0.2f, 0.8f * a});
    }
    for (auto& unit : ammoUnits_) { scaleAlpha(unit.get()); }
    for (auto& unit : mgAmmoUnits_) { scaleAlpha(unit.get()); }
    if (weaponBg_) { weaponBg_->SetColor({1.0f, 1.0f, 1.0f, a}); }
    if (weaponSelectCursor_) { weaponSelectCursor_->SetColor({1.0f, 1.0f, 1.0f, a}); }
    scaleAlpha(weaponHandgunIcon_.get());
    scaleAlpha(weaponMachineGunIcon_.get());
    scaleAlpha(weaponMachineGunAmmoGetIcon_.get());
}

bool ShootingPlayerController::LoadBalanceConfig(const std::string& configPath) {
  nlohmann::json root;
  if (!JsonConfig::LoadFromFile(configPath, root)) {
    return false;
  }
  if (root.contains("player") && root["player"].is_object()) {
    const auto& p = root["player"];
    eyeHeight_ = p.value("eyeHeight", eyeHeight_);
    coverDepth_ = p.value("coverDepth", coverDepth_);
    coverEasingSpeed_ = p.value("coverEasingSpeed", coverEasingSpeed_);
    coverYTarget_ = coverDepth_ * 0.8f;
  }
  return true;
}

bool ShootingPlayerController::SaveBalanceConfig(const std::string& configPath) const {
  nlohmann::json root;
  JsonConfig::LoadFromFile(configPath, root);
  root["player"] = {
      { "eyeHeight", eyeHeight_ },
      { "coverDepth", coverDepth_ },
      { "coverEasingSpeed", coverEasingSpeed_ }
  };
  return JsonConfig::SaveToFile(configPath, root);
}

void ShootingPlayerController::Initialize(const std::string& crosshairPath) {
  LoadBalanceConfig();
  handgunWeapon_ = std::make_unique<DataDrivenWeapon>(FindWeaponSpec(WeaponType::Handgun));
  machineGunWeapon_ = std::make_unique<DataDrivenWeapon>(FindWeaponSpec(WeaponType::MachineGun));
  activeWeapon_ = handgunWeapon_.get();
  TextureManager::GetInstance()->LoadTexture(crosshairPath);
  TextureManager::GetInstance()->LoadTexture("white.png");
  TextureManager::GetInstance()->LoadTexture("ui/weaponBG.png");
  TextureManager::GetInstance()->LoadTexture("ui/weaponSelectCursor.png");
  TextureManager::GetInstance()->LoadTexture("ui/hundgunIcon.png");
  TextureManager::GetInstance()->LoadTexture("ui/machinegunIcon.png");
  TextureManager::GetInstance()->LoadTexture("ui/machinegunAmmoIcon.png");
  TextureManager::GetInstance()->LoadTexture("ui/machinegunAmmoGetIcon.png");

  // 照準スプライト
  crosshair_ = std::make_unique<Sprite>();
  crosshair_->Initialize(crosshairPath);
  crosshair_->SetAnchorPoint({0.5f, 0.5f});
  crosshair_->SetScale({64.0f, 64.0f});
  crosshair_->SetColor(crosshairSettings_.colorNoAim);

  // 弾薬UI
  ammoBg_ = std::make_unique<Sprite>();
  ammoBg_->Initialize("white.png");
  ammoBg_->SetTranslate({30.0f, 640.0f});
  ammoBg_->SetScale({200.0f, 40.0f});
  ammoBg_->SetColor({0.2f, 0.2f, 0.2f, 0.8f});

  ammoUnits_.clear();
  ammoCurrentX_.clear();
  ammoTargetX_.clear();
  for (int i = 0; i < kMaxAmmo; ++i) {
    auto unit = std::make_unique<Sprite>();
    unit->Initialize("white.png");
    unit->SetScale({12.0f, 24.0f});
    unit->SetColor({183.0f / 255.0f, 132.0f / 255.0f, 48.0f / 255.0f, 1.0f});

    float initX = 202.0f - i * 20.0f;
    ammoUnits_.push_back(std::move(unit));
    ammoCurrentX_.push_back(initX);
    ammoTargetX_.push_back(initX);
  }

  // マシンガン残弾UI（細い銃弾60発分）
  mgAmmoUnits_.clear();
  mgAmmoCurrentX_.clear();
  mgAmmoTargetX_.clear();
  for (int i = 0; i < kMaxMachineGunAmmo; ++i) {
    auto unit = std::make_unique<Sprite>();
    unit->Initialize("white.png");
    unit->SetScale({2.0f, 24.0f});
    unit->SetColor({1.0f, 0.65f, 0.15f, 1.0f});

    float initX = 218.0f - i * 3.0f;
    mgAmmoUnits_.push_back(std::move(unit));
    mgAmmoCurrentX_.push_back(initX);
    mgAmmoTargetX_.push_back(initX);
  }

  // 武器選択UI
  weaponBg_ = std::make_unique<Sprite>();
  weaponBg_->Initialize("ui/weaponBG.png");
  weaponBg_->SetAnchorPoint({0.5f, 0.5f});
  weaponBg_->SetTranslate(weaponBgPos_);
  weaponBg_->SetScale(weaponBgSize_);
  weaponBg_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});

  weaponSelectCursor_ = std::make_unique<Sprite>();
  weaponSelectCursor_->Initialize("ui/weaponSelectCursor.png");
  weaponSelectCursor_->SetAnchorPoint({0.5f, 0.5f});
  weaponSelectCursor_->SetTranslate(weaponHandgunPos_);
  weaponSelectCursor_->SetScale(weaponCursorSize_);
  weaponSelectCursor_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});

  weaponHandgunIcon_ = std::make_unique<Sprite>();
  weaponHandgunIcon_->Initialize("ui/hundgunIcon.png");
  weaponHandgunIcon_->SetAnchorPoint({0.5f, 0.5f});
  weaponHandgunIcon_->SetTranslate(weaponHandgunPos_);
  weaponHandgunIcon_->SetScale(weaponIconSize_);
  weaponHandgunIcon_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});

  weaponMachineGunIcon_ = std::make_unique<Sprite>();
  weaponMachineGunIcon_->Initialize("ui/machinegunIcon.png");
  weaponMachineGunIcon_->SetAnchorPoint({0.5f, 0.5f});
  weaponMachineGunIcon_->SetTranslate(weaponMachineGunPos_);
  weaponMachineGunIcon_->SetScale(weaponIconSize_);
  weaponMachineGunIcon_->SetColor({0.5f, 0.5f, 0.5f, 0.25f});

  weaponMachineGunAmmoGetIcon_ = std::make_unique<Sprite>();
  weaponMachineGunAmmoGetIcon_->Initialize("ui/machinegunAmmoGetIcon.png");
  weaponMachineGunAmmoGetIcon_->SetAnchorPoint({0.5f, 0.5f});
  weaponMachineGunAmmoGetIcon_->SetTranslate(weaponMachineGunPos_);
  weaponMachineGunAmmoGetIcon_->SetScale(weaponIconSize_);
  weaponMachineGunAmmoGetIcon_->SetColor({1.0f, 1.0f, 1.0f, 0.0f});

  ResetState(true);
}

void ShootingPlayerController::Finalize() {
  ammoDropEffects_.clear();
  weaponMachineGunAmmoGetIcon_.reset();
  ammoGetEffectTimer_ = 0.0f;
}

void ShootingPlayerController::ResetState(bool resetMachineGunAmmo) {
  hp_ = kMaxHp;
  if (!handgunWeapon_) handgunWeapon_ = std::make_unique<DataDrivenWeapon>(FindWeaponSpec(WeaponType::Handgun));
  if (!machineGunWeapon_) machineGunWeapon_ = std::make_unique<DataDrivenWeapon>(FindWeaponSpec(WeaponType::MachineGun));
  activeWeapon_ = handgunWeapon_.get();
  handgunWeapon_->SetAmmo(kMaxAmmo);
  if (resetMachineGunAmmo) {
    machineGunWeapon_->SetAmmo(0);
  }
  shootCooldownTimer_ = 0.0f;
  ammoGetEffectTimer_ = 0.0f;
  ammoDropEffects_.clear();
  isCovering_ = false;
  coverYOffset_ = 0.0f;
  reloadTimer_ = 0.0f;
  lastReloadCount_ = 0;
  reloadCompletedFlag_ = false;
  canShoot_ = true;
}

void ShootingPlayerController::ResetAmmoUnitsLayout() {
  for (int i = 0; i < kMaxAmmo; ++i) {
    float initX = 202.0f - i * 20.0f;
    ammoCurrentX_[i] = initX;
    ammoTargetX_[i] = initX;
    ammoUnits_[i]->SetTranslate({initX, 648.0f});
    ammoUnits_[i]->SetColor({183.0f / 255.0f, 132.0f / 255.0f, 48.0f / 255.0f, 1.0f});
    ammoUnits_[i]->Update();
  }
  for (int i = 0; i < kMaxMachineGunAmmo; ++i) {
    if (i < static_cast<int>(mgAmmoUnits_.size()) && mgAmmoUnits_[i]) {
      float initX = 218.0f - i * 3.0f;
      mgAmmoCurrentX_[i] = initX;
      mgAmmoTargetX_[i] = initX;
      mgAmmoUnits_[i]->SetTranslate({initX, 648.0f});
      mgAmmoUnits_[i]->SetColor({1.0f, 0.65f, 0.15f, 1.0f});
      mgAmmoUnits_[i]->Update();
    }
  }
}

void ShootingPlayerController::ResetCover() {
  isCovering_ = false;
  coverYOffset_ = 0.0f;
  reloadTimer_ = 0.0f;
}

void ShootingPlayerController::SetForceCover(bool covering) {
  isCovering_ = covering;
  coverYOffset_ = covering ? coverDepth_ : 0.0f;
  if (!covering) {
    reloadTimer_ = 0.0f;
  }
}

void ShootingPlayerController::TickInvincibleTimer(float deltaTime) {
  if (sectionJumpInvincibleTimer_ > 0.0f) {
    sectionJumpInvincibleTimer_ -= deltaTime;
    if (sectionJumpInvincibleTimer_ < 0.0f) {
      sectionJumpInvincibleTimer_ = 0.0f;
    }
  }
}

void ShootingPlayerController::UpdateCoverAndWeapon(bool isDemoMode, bool demoIsCovering, Camera* camera, ShootingEffectManager* effectManager) {
  if (shootCooldownTimer_ > 0.0f) {
    shootCooldownTimer_ -= ApplicationConfig::kDeltaTime;
    if (shootCooldownTimer_ < 0.0f) {
      shootCooldownTimer_ = 0.0f;
    }
  }

  // 右クリックによる武器切り替え（ハンドガン ⇔ マシンガン）
  if (Input::GetInstance()->IsMouseButtonTriggered(1)) {
    activeWeapon_ = (activeWeapon_ == handgunWeapon_.get()) ? machineGunWeapon_.get() : handgunWeapon_.get();
  }

  // 隠れるアクションの更新
  isCovering_ = isDemoMode ? demoIsCovering : Input::GetInstance()->IsKeyDown(DIK_SPACE);
  if (isCovering_) {
    if (handgunWeapon_ && handgunWeapon_->GetAmmo() < handgunWeapon_->GetMaxAmmo()) {
      reloadTimer_ += ApplicationConfig::kDeltaTime;
      if (reloadTimer_ >= kReloadDuration) {
        handgunWeapon_->SetAmmo(handgunWeapon_->GetMaxAmmo());
        reloadTimer_ = 0.0f;
        reloadCompletedFlag_ = true;

        if (camera && effectManager) {
          Vector3 camPos = camera->GetTranslate();
          Vector3 camRot = camera->GetRotate();
          Vector3 forward = {std::sin(camRot.y), 0.0f, std::cos(camRot.y)};
          Vector3 spawnPos = Add(camPos, Multiply(1.5f, forward));
          effectManager->EmitReloadComplete(spawnPos);
        }
      }
    }
  } else {
    reloadTimer_ = 0.0f;
  }

  // カバーYオフセットのイージング更新
  float targetOffset = isCovering_ ? coverDepth_ : 0.0f;
  coverYOffset_ += (targetOffset - coverYOffset_) * coverEasingSpeed_;
}

void ShootingPlayerController::UpdateCrosshair(const Vector2& mousePos, bool isAiming) {
  if (!crosshair_) return;
  crosshair_->SetTranslate(mousePos);
  crosshair_->SetColor(isAiming ? crosshairSettings_.colorAim : crosshairSettings_.colorNoAim);
  crosshair_->Update();
}

void ShootingPlayerController::FadeCrosshair(float remainAlpha) {
  if (!crosshair_) return;
  Vector4 cCol = crosshairSettings_.colorNoAim;
  cCol.w *= remainAlpha;
  crosshair_->SetColor(cCol);
}

bool ShootingPlayerController::TryFire(bool isDemoMode, bool demoShootTriggered) {
  if (!canShoot_ || isCovering_ || shootCooldownTimer_ > 0.0f || !activeWeapon_) {
    return false;
  }

  bool infinite = isDebugInfiniteAmmo_ ||
                  (isInfiniteHandgunAmmo_ && GetCurrentWeapon() == WeaponType::Handgun);
  if (activeWeapon_->WantsFireInput(isDemoMode, demoShootTriggered) &&
      activeWeapon_->TryConsumeShot(infinite)) {
    shootCooldownTimer_ = activeWeapon_->GetFireInterval();
    return true;
  }

  return false;
}

bool ShootingPlayerController::ApplyDamage(int damage) {
  hp_ = (std::max)(0, hp_ - damage);
  return hp_ <= 0;
}

void ShootingPlayerController::OnEliteEnemyDefeated(const Vector3& worldPos) {
  if (machineGunWeapon_) {
    machineGunWeapon_->AddAmmo(kEliteDropMachineGunAmmo);
  }

  MachineGunAmmoDropEffect drop;
  drop.baseWorldPos = Add(worldPos, {0.0f, 1.8f, 0.0f});
  drop.timer = 0.0f;
  drop.sprite = std::make_unique<Sprite>();
  drop.sprite->Initialize("ui/machinegunAmmoIcon.png");
  drop.sprite->SetAnchorPoint({0.5f, 0.5f});
  drop.sprite->SetScale({64.0f, 32.0f});
  ammoDropEffects_.push_back(std::move(drop));

  if (ammoGetEffectTimer_ <= 0.0f) {
    ammoGetEffectTimer_ = 2.0f;
  }
}

void ShootingPlayerController::UpdateUI(const Camera& camera, float clientWidth, float clientHeight) {
  // 1. 弾薬UIの更新
  const int handgunAmmo = GetAmmo();
  bool isReloading = isCovering_ && (handgunAmmo < kMaxAmmo);

  if (isReloading) {
    float t = reloadTimer_ / (kReloadDuration * 0.85f);
    if (t > 1.0f) t = 1.0f;
    int reloadCount = static_cast<int>(t * kMaxAmmo);
    float blinkAlpha = 0.4f + 0.6f * std::abs(std::sin(reloadTimer_ * 20.0f));

    if (reloadCount > lastReloadCount_) {
      for (int i = 9 - reloadCount; i <= 9 - 1 - lastReloadCount_; ++i) {
        if (i >= 0 && i < kMaxAmmo) {
          ammoCurrentX_[i] = 202.0f;
        }
      }
    }
    lastReloadCount_ = reloadCount;

    for (int i = 0; i < kMaxAmmo; ++i) {
      if (i >= 9 - reloadCount) {
        ammoTargetX_[i] = 202.0f - (i + reloadCount - 9) * 20.0f;
        ammoCurrentX_[i] += (ammoTargetX_[i] - ammoCurrentX_[i]) * 0.15f;
        ammoUnits_[i]->SetTranslate({ammoCurrentX_[i], 648.0f});
        ammoUnits_[i]->SetColor({183.0f / 255.0f, 132.0f / 255.0f, 48.0f / 255.0f, blinkAlpha});
      } else {
        ammoUnits_[i]->SetColor({0.0f, 0.0f, 0.0f, 0.0f});
      }
      ammoUnits_[i]->Update();
    }
    for (int i = 0; i < kMaxMachineGunAmmo; ++i) {
      if (i < static_cast<int>(mgAmmoUnits_.size()) && mgAmmoUnits_[i]) {
        mgAmmoUnits_[i]->SetColor({0.0f, 0.0f, 0.0f, 0.0f});
        mgAmmoUnits_[i]->Update();
      }
    }
  } else {
    lastReloadCount_ = 0;
    if (activeWeapon_) {
      activeWeapon_->UpdateAmmoUI(ammoUnits_, ammoCurrentX_, ammoTargetX_, mgAmmoUnits_, mgAmmoCurrentX_, mgAmmoTargetX_);
    }
  }
  if (ammoBg_) {
    ammoBg_->Update();
  }

  // 2. 武器選択UIの更新
  if (weaponBg_) {
    weaponBg_->SetTranslate(weaponBgPos_);
    weaponBg_->SetScale(weaponBgSize_);
    weaponBg_->Update();
  }

  if (weaponSelectCursor_ && activeWeapon_) {
    const Vector2& targetCursorPos = activeWeapon_->GetCursorTargetPos(weaponHandgunPos_, weaponMachineGunPos_);
    weaponSelectCursor_->SetTranslate(targetCursorPos);
    weaponSelectCursor_->SetScale(weaponCursorSize_);
    weaponSelectCursor_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
    weaponSelectCursor_->Update();
  }

  if (weaponHandgunIcon_) {
    weaponHandgunIcon_->SetTranslate(weaponHandgunPos_);
    weaponHandgunIcon_->SetScale(weaponIconSize_);
    weaponHandgunIcon_->SetColor(handgunAmmo > 0 ? Vector4{1.0f, 1.0f, 1.0f, 1.0f} : Vector4{0.5f, 0.5f, 0.5f, 0.25f});
    weaponHandgunIcon_->Update();
  }

  if (weaponMachineGunIcon_) {
    weaponMachineGunIcon_->SetTranslate(weaponMachineGunPos_);
    weaponMachineGunIcon_->SetScale(weaponIconSize_);
    weaponMachineGunIcon_->SetColor(GetMachineGunAmmo() > 0 ? Vector4{1.0f, 1.0f, 1.0f, 1.0f} : Vector4{0.5f, 0.5f, 0.5f, 0.25f});
    weaponMachineGunIcon_->Update();
  }

  if (weaponMachineGunAmmoGetIcon_ && ammoGetEffectTimer_ > 0.0f) {
    ammoGetEffectTimer_ -= ApplicationConfig::kDeltaTime;
    if (ammoGetEffectTimer_ < 0.0f) {
      ammoGetEffectTimer_ = 0.0f;
    }
    weaponMachineGunAmmoGetIcon_->SetTranslate(weaponMachineGunPos_);
    weaponMachineGunAmmoGetIcon_->SetScale(weaponIconSize_);
    float blinkPhase = std::fmod(2.0f - ammoGetEffectTimer_, 0.20f);
    float alpha = (blinkPhase < 0.10f) ? 1.0f : 0.0f;
    weaponMachineGunAmmoGetIcon_->SetColor({1.0f, 1.0f, 1.0f, alpha});
    weaponMachineGunAmmoGetIcon_->Update();
  }

  // 3. エリート兵撃破時の弾薬ドロップ頭上アイコン演出の更新
  const Matrix4x4& vp = camera.GetViewProjectionMatrix();
  const Vector3& camPos = camera.GetTranslate();
  const Vector3& camRot = camera.GetRotate();
  Vector3 camForward = Normalize(TransformVector({0.0f, 0.0f, 1.0f}, MakeRotateXYZMatrix(camRot)));
  Vector3 camRight = {std::cos(camRot.y), 0.0f, -std::sin(camRot.y)};

  constexpr float kPopupMoveDuration = 0.55f;
  constexpr float kPopupEndTime = 0.65f;
  constexpr float kAbsorbDuration = 0.45f;
  constexpr float kTotalDuration = kPopupEndTime + kAbsorbDuration;

  for (auto it = ammoDropEffects_.begin(); it != ammoDropEffects_.end();) {
    it->timer += ApplicationConfig::kDeltaTime;
    float t = it->timer;
    if (t >= kTotalDuration) {
      if (ammoGetEffectTimer_ < 0.8f) {
        ammoGetEffectTimer_ = 0.8f;
      }
      it = ammoDropEffects_.erase(it);
      continue;
    }

    it->isVisible = false;

    if (t < kPopupEndTime) {
      // フェーズ1：敵の頭上にポップアップ表示
      float tMove = (std::min)(t, kPopupMoveDuration);
      float yOffset = 3.6f * tMove - 4.0f * tMove * tMove;
      float xOffset = 0.35f * tMove;

      Vector3 currentWorldPos = {
          it->baseWorldPos.x + camRight.x * xOffset,
          it->baseWorldPos.y + yOffset,
          it->baseWorldPos.z + camRight.z * xOffset
      };

      Vector3 toPos = Subtract(currentWorldPos, camPos);
      if (Dot(toPos, camForward) > 0.1f && it->sprite) {
        Vector3 ndc = TransformPoint(currentWorldPos, vp);
        if (ndc.z >= 0.0f && ndc.z <= 1.0f) {
          float screenX = (ndc.x * 0.5f + 0.5f) * clientWidth;
          float screenY = (1.0f - (ndc.y * 0.5f + 0.5f)) * clientHeight;

          it->absorbStartScreenPos = {screenX, screenY};
          it->hasAbsorbStartPos = true;

          it->sprite->SetTranslate({screenX, screenY});
          it->sprite->SetScale({64.0f, 32.0f});
          it->sprite->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
          it->sprite->Update();
          it->isVisible = true;
        }
      }
    } else if (it->sprite) {
      // フェーズ2：武器アイコン（マシンガン）へ向かって吸収されるように移動
      if (!it->hasAbsorbStartPos) {
        it->absorbStartScreenPos = {clientWidth * 0.5f, clientHeight * 0.35f};
        it->hasAbsorbStartPos = true;
      }

      float rawU = (t - kPopupEndTime) / kAbsorbDuration;
      rawU = (std::clamp)(rawU, 0.0f, 1.0f);
      // 終盤に向けて加速するイージング（吸い込まれる動き）
      float u = rawU * rawU;
      float invU = 1.0f - u;

      const Vector2& startPos = it->absorbStartScreenPos;
      const Vector2& endPos = weaponMachineGunPos_;
      Vector2 controlPos = {
          (startPos.x + endPos.x) * 0.5f,
          (std::min)(startPos.y, endPos.y) - 60.0f
      };

      Vector2 screenPos = {
          invU * invU * startPos.x + 2.0f * invU * u * controlPos.x + u * u * endPos.x,
          invU * invU * startPos.y + 2.0f * invU * u * controlPos.y + u * u * endPos.y
      };

      float scaleFactor = 1.0f - 0.5f * u;
      float alpha = (rawU > 0.80f) ? (1.0f - (rawU - 0.80f) / 0.20f) : 1.0f;
      alpha = (std::clamp)(alpha, 0.0f, 1.0f);

      it->sprite->SetTranslate(screenPos);
      it->sprite->SetScale({64.0f * scaleFactor, 32.0f * scaleFactor});
      it->sprite->SetColor({1.0f, 1.0f, 1.0f, alpha});
      it->sprite->Update();
      it->isVisible = true;
    }
    ++it;
  }
}

void ShootingPlayerController::DrawAmmoAndWeaponUI() {
  if (ammoBg_) {
    ammoBg_->Draw();
  }
  if (activeWeapon_) {
    activeWeapon_->DrawAmmoUI(ammoUnits_, mgAmmoUnits_);
  }

  if (weaponBg_) weaponBg_->Draw();
  if (weaponSelectCursor_) weaponSelectCursor_->Draw();
  if (weaponHandgunIcon_) weaponHandgunIcon_->Draw();
  if (weaponMachineGunIcon_) weaponMachineGunIcon_->Draw();
  if (ammoGetEffectTimer_ > 0.0f && weaponMachineGunAmmoGetIcon_) {
    weaponMachineGunAmmoGetIcon_->Draw();
  }
}

void ShootingPlayerController::DrawDropEffects() {
  for (auto& drop : ammoDropEffects_) {
    if (drop.isVisible && drop.sprite) {
      drop.sprite->Draw();
    }
  }
}

void ShootingPlayerController::ClearDropEffects() {
  ammoDropEffects_.clear();
  ammoGetEffectTimer_ = 0.0f;
}

void ShootingPlayerController::DrawCrosshair() {
  if (crosshair_) {
    crosshair_->Draw();
  }
}

bool ShootingPlayerController::IsInvincible(bool isAutoClearing) const {
  if (isAutoClearing || isDebugInvincible_ || sectionJumpInvincibleTimer_ > 0.0f) {
    return true;
  }
  if (isCovering_ && coverYOffset_ <= coverYTarget_) {
    return true;
  }
  return false;
}

bool ShootingPlayerController::HasCurrentWeaponAmmo() const {
  int currentAmmo = activeWeapon_ ? activeWeapon_->GetAmmo() : 0;
  return currentAmmo > 0 || isDebugInfiniteAmmo_;
}

#ifdef USE_IMGUI
void ShootingPlayerController::UpdateGlobalDebugImGui() {
  const int handgunAmmo = GetAmmo();
  ImGui::Text("Player HP: %d / %d", hp_, kMaxHp);
  if (ImGui::Button("Reset Player HP")) {
    hp_ = kMaxHp;
  }
  ImGui::Text(hp_ > 0 ? "Player is Alive" : "Player is Dead");
  ImGui::Separator();
  ImGui::Text("Ammo: %d / %d", handgunAmmo, kMaxAmmo);
  ImGui::Text("Covering (SPACE): %s", isCovering_ ? "YES (Invincible)" : "NO");
  if (isCovering_ && handgunAmmo < kMaxAmmo) {
    ImGui::ProgressBar(reloadTimer_ / kReloadDuration, ImVec2(0.0f, 0.0f), "Reloading...");
  }
  ImGui::Checkbox("Debug Infinite Ammo", &isDebugInfiniteAmmo_);
  ImGui::Checkbox("Debug Invincible", &isDebugInvincible_);
  if (sectionJumpInvincibleTimer_ > 0.0f) {
    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.0f, 1.0f), "Jump Invincible: %.2fs", sectionJumpInvincibleTimer_);
  }
}

void ShootingPlayerController::UpdateCoverImGui(bool isAutoClearing) {
  struct PlayerCoverSnapshot {
    float eyeHeight;
    float coverDepth;
    float coverEasingSpeed;
  };
  static CommandHistory sCoverHistory;
  static ImGuiConfig::EditSession<PlayerCoverSnapshot> sCoverEditSession;

  auto capture = [this]() -> PlayerCoverSnapshot {
    return { eyeHeight_, coverDepth_, coverEasingSpeed_ };
  };
  auto apply = [this](const PlayerCoverSnapshot& snap) {
    eyeHeight_ = snap.eyeHeight;
    coverDepth_ = snap.coverDepth;
    coverEasingSpeed_ = snap.coverEasingSpeed;
    coverYTarget_ = coverDepth_ * 0.8f;
  };

  ImGui::Text("Player Height & Cover");
  ImGuiConfig::DrawConfigToolbar(
      "PlayerCoverConfigToolbar",
      sCoverHistory,
      [this]() { return SaveBalanceConfig(); },
      [this, &capture, &apply]() {
        const PlayerCoverSnapshot before = capture();
        if (!LoadBalanceConfig()) {
          return false;
        }
        const PlayerCoverSnapshot after = capture();
        sCoverHistory.RecordExecuted(std::make_unique<SnapshotCommand<PlayerCoverSnapshot>>(
            before, after, apply, "Reload shooting_balance.json"));
        return true;
      });

  sCoverEditSession.BeginFrame(capture());
  bool anyEdited = false;
  anyEdited |= ImGui::DragFloat("Eye Height (m)", &eyeHeight_, 0.05f, 0.0f, 3.0f, "%.2f");
  if (ImGui::DragFloat("Cover Depth (m)", &coverDepth_, 0.05f, -2.5f, -0.1f, "%.2f")) {
    coverYTarget_ = coverDepth_ * 0.8f;
    anyEdited = true;
  }
  anyEdited |= ImGui::DragFloat("Cover Easing Speed", &coverEasingSpeed_, 0.01f, 0.02f, 0.5f, "%.2f");
  sCoverEditSession.EndFrame(capture(), anyEdited, sCoverHistory, apply, "Edit Player Cover");
  ImGui::Text("Cover Offset: %.2f (Invincible: %s)", coverYOffset_, IsInvincible(isAutoClearing) ? "YES" : "NO");
}

void ShootingPlayerController::UpdateStatusImGui() {
  const int handgunAmmo = GetAmmo();
  ImGui::Text("Weapon: %s", activeWeapon_ ? activeWeapon_->GetName() : "Handgun");
  ImGui::Text("Player HP: %d / %d", hp_, kMaxHp);
  ImGui::Text("Handgun Ammo: %d / %d", handgunAmmo, kMaxAmmo);
  ImGui::Text("MachineGun Ammo: %d / %d", GetMachineGunAmmo(), kMaxMachineGunAmmo);
  ImGui::Text("Covering (SPACE): %s", isCovering_ ? "YES (Invincible)" : "NO");
  if (isCovering_ && handgunAmmo < kMaxAmmo) {
    ImGui::ProgressBar(reloadTimer_ / kReloadDuration, ImVec2(0.0f, 0.0f), "Reloading...");
  }
}

void ShootingPlayerController::UpdateWeaponLayoutImGui() {
  if (ImGui::TreeNode("Weapon UI Layout")) {
    ImGui::DragFloat2("Bg Pos##Weapon", &weaponBgPos_.x, 1.0f);
    ImGui::DragFloat2("Bg Size##Weapon", &weaponBgSize_.x, 1.0f);
    ImGui::DragFloat2("Cursor Size##Weapon", &weaponCursorSize_.x, 1.0f);
    ImGui::DragFloat2("Handgun Pos##Weapon", &weaponHandgunPos_.x, 1.0f);
    ImGui::DragFloat2("MachineGun Pos##Weapon", &weaponMachineGunPos_.x, 1.0f);
    ImGui::DragFloat2("Icon Size##Weapon", &weaponIconSize_.x, 1.0f);
    ImGui::TreePop();
  }
}
#endif // USE_IMGUI
