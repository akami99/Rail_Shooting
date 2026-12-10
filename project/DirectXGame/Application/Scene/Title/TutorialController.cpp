#include "TutorialController.h"
#include "Camera.h"
#include "MathUtils.h"
#include "Object3d.h"
#include "Game/ShootingEffectManager.h"
#include "Game/ShootingPlayerController.h"
#include <algorithm>
#include <cmath>
#include <limits>

using namespace AreneMikanEngine;
using namespace MathUtils;

namespace {
constexpr Vector4 kNormalColor = { 1.0f, 1.0f, 1.0f, 1.0f };
constexpr Vector4 kEliteColor = { 1.0f, 0.2f, 0.2f, 1.0f };
constexpr Vector4 kEngineerColor = { 1.0f, 0.8f, 0.2f, 1.0f };
constexpr Vector3 kTutorialShootOffset = { -0.3f, 1.0f, -0.5f };
constexpr float kTutorialNormalBulletSpeed = 0.45f;
constexpr float kTutorialJammingBulletSpeed = 0.45f;
constexpr float kTutorialBlastBulletSpeed = 0.28f;
constexpr int kTutorialDamageAmount = 10;        // 1メモリ分 (kDirectDamage相当)
constexpr int kTutorialCoverBlastDamage = 2;     // kEngineerBlastDamage相当
} // namespace

// =========================================================================
// State Pattern 実装（全8ステップ）
// =========================================================================
class TutorialController::ShootTargetStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kShootTarget; }
    const char* GetStepName(const TutorialController&) const override { return "1. Shoot Targets"; }
    void OnEnter(TutorialController& controller, Context& ctx) override {
        if (ctx.playerController) {
            ctx.playerController->SetCurrentWeapon(ShootingPlayerController::WeaponType::kHandgun);
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
        }
        controller.SetupTargets(ctx, kNormalColor, 1, false, true, false, true);
    }
    void Update(TutorialController& controller, Context& ctx) override;
};

class TutorialController::AmmoDropStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kAmmoDrop; }
    const char* GetStepName(const TutorialController&) const override { return "2. Ammo Drop (Elite)"; }
    void OnEnter(TutorialController& controller, Context& ctx) override {
        if (ctx.playerController) {
            ctx.playerController->SetCurrentWeapon(ShootingPlayerController::WeaponType::kHandgun);
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
        }
        controller.SetupTargets(ctx, kEliteColor, 3, true, true, false, true);
    }
    void Update(TutorialController& controller, Context& ctx) override;
};

class TutorialController::SwitchWeaponStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kSwitchWeapon; }
    const char* GetStepName(const TutorialController&) const override { return "3. Switch Weapon (MachineGun)"; }
    void OnEnter(TutorialController& controller, Context& ctx) override {
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
            if (ctx.playerController->GetMachineGunAmmo() <= 0) {
                ctx.playerController->SetMachineGunAmmo(ShootingPlayerController::kEliteDropMachineGunAmmo);
            }
        }
        controller.SetupTargets(ctx, kEliteColor, 3, true, false, false, true);
    }
    void OnTargetKilled(TutorialController&, TargetView& target, Context& ctx) override {
        if (ctx.playerController) {
            bool isMachineGun = (ctx.playerController->GetCurrentWeapon() == ShootingPlayerController::WeaponType::kMachineGun);
            if (target.preventAutoRise) {
                *target.preventAutoRise = isMachineGun;
            }
        }
    }
    void Update(TutorialController& controller, Context& ctx) override;
};

class TutorialController::ReloadStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kReload; }
    const char* GetStepName(const TutorialController&) const override { return "4. Cover Reload"; }
    void OnEnter(TutorialController& controller, Context& ctx) override {
        if (ctx.playerController) {
            ctx.playerController->SetCurrentWeapon(ShootingPlayerController::WeaponType::kHandgun);
            ctx.playerController->SetInfiniteHandgunAmmo(false);
            ctx.playerController->SetHandgunAmmo(2);
            ctx.playerController->SetCanShoot(true);
            ctx.playerController->ConsumeReloadCompleted();
        }
        // リロードに集中できるよう的は伏せたままにする
        controller.SetupTargets(ctx, kNormalColor, 1, false, true, true, false);
    }
    void Update(TutorialController& controller, Context& ctx) override;
};

class TutorialController::CoverStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kCover; }
    const char* GetStepName(const TutorialController&) const override { return "5. Cover (3 times)"; }
    void OnEnter(TutorialController& controller, Context& ctx) override {
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(false);
            ctx.playerController->HealToFull();
        }
        controller.coverSuccessCount_ = 0;
        controller.shootTimer_ = 1.2f;
        controller.SetupTargets(ctx, kNormalColor, 1, false, true, true, true);
    }
    void Update(TutorialController& controller, Context& ctx) override;
};

class TutorialController::SpecialAmmoStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kSpecialAmmo; }
    const char* GetStepName(const TutorialController& controller) const override {
        return (controller.specialSubPhase_ == SpecialSubPhase::kJamming) ? "6a. Jamming Shot" : "6b. Explosive Shot";
    }
    void OnEnter(TutorialController& controller, Context& ctx) override {
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(false);
            ctx.playerController->HealToFull();
        }
        controller.specialSubPhase_ = SpecialSubPhase::kJamming;
        controller.specialShotsFired_ = 0;
        controller.specialShotsResolved_ = 0;
        controller.shootTimer_ = 1.2f;
        controller.SetupTargets(ctx, kNormalColor, 1, false, true, true, true);
    }
    bool TryHitBlastProjectile(TutorialController& controller, const Vector3& rayOrigin,
                               const Vector3& rayDir, Context& ctx) override {
        if (controller.specialSubPhase_ != SpecialSubPhase::kBlast || !ctx.projectiles) {
            return false;
        }
        float closestT = (std::numeric_limits<float>::max)();
        EnemyProjectile* hitProj = nullptr;

        for (auto& p : *ctx.projectiles) {
            if (!p || p->IsDead() || !p->IsExplosive()) continue;
            Vector3 projPos = p->GetPosition();
            Vector3 toProj = Subtract(projPos, rayOrigin);
            float t = Dot(toProj, rayDir);
            if (t > 0.0f && t < closestT) {
                Vector3 closestPoint = Add(rayOrigin, Multiply(t, rayDir));
                if (Length(Subtract(projPos, closestPoint)) < p->GetRadius() * 1.4f) {
                    closestT = t;
                    hitProj = p.get();
                }
            }
        }

        if (!hitProj) {
            return false;
        }

        Vector3 pPos = hitProj->GetPosition();
        if (ctx.effectManager) {
            ctx.effectManager->EmitPlayerHit(pPos);
        }
        bool destroyed = hitProj->ApplyDamage(1);
        if (destroyed) {
            if (ctx.effectManager) {
                ctx.effectManager->EmitSpark(pPos, 24);
            }
            controller.specialShotsResolved_++;
        } else if (ctx.effectManager) {
            ctx.effectManager->EmitAmmoSpark(pPos, 6);
        }
        return true;
    }
    void OnProjectileResolved(TutorialController& controller) override {
        controller.specialShotsResolved_++;
    }
    void Update(TutorialController& controller, Context& ctx) override;
};

class TutorialController::TimerStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kTimer; }
    const char* GetStepName(const TutorialController&) const override { return "7. Timer Countdown"; }
    void OnEnter(TutorialController& controller, Context& ctx) override {
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
            ctx.playerController->HealToFull();
        }
        controller.timerCountdown_ = 5.0f;
        controller.SetupTargets(ctx, kNormalColor, 1, false, true, true, true);
    }
    float GetDisplayTimer(const TutorialController& controller) const override {
        return controller.timerCountdown_;
    }
    void Update(TutorialController& controller, Context& ctx) override;
};

class TutorialController::CompletedStepState final : public TutorialController::ITutorialStepState {
public:
    Step GetStep() const override { return Step::kCompleted; }
    const char* GetStepName(const TutorialController&) const override { return "Completed"; }
    void OnEnter(TutorialController& controller, Context&) override {
        controller.isFinished_ = true;
    }
    void Update(TutorialController&, Context&) override {}
};

void TutorialController::ShootTargetStepState::Update(TutorialController& controller, Context& ctx) {
    if (AreAllTargetsDown(ctx)) {
        controller.ChangeStepState(std::make_unique<AmmoDropStepState>(), ctx);
    }
}

void TutorialController::AmmoDropStepState::Update(TutorialController& controller, Context& ctx) {
    if (AreAllTargetsDown(ctx)) {
        controller.ChangeStepState(std::make_unique<SwitchWeaponStepState>(), ctx);
    }
}

void TutorialController::SwitchWeaponStepState::Update(TutorialController& controller, Context& ctx) {
    // ハンドガンで倒された的は自動復帰するので、復活した際にHPをリセットする
    for (auto& t : ctx.targets) {
        if (t.canBeShot && t.canBeShot() && t.hp && t.maxHp && *t.hp <= 0) {
            *t.hp = *t.maxHp;
        }
    }
    if (AreAllTargetsDown(ctx)) {
        bool allNonRespawn = true;
        for (const auto& t : ctx.targets) {
            if (!t.preventAutoRise || !(*t.preventAutoRise)) {
                allNonRespawn = false;
                break;
            }
        }
        if (allNonRespawn) {
            controller.ChangeStepState(std::make_unique<ReloadStepState>(), ctx);
        }
    }
}

void TutorialController::ReloadStepState::Update(TutorialController& controller, Context& ctx) {
    if (ctx.playerController && ctx.playerController->ConsumeReloadCompleted()) {
        ctx.playerController->SetInfiniteHandgunAmmo(true);
        controller.ChangeStepState(std::make_unique<CoverStepState>(), ctx);
    }
}

void TutorialController::CoverStepState::Update(TutorialController& controller, Context& ctx) {
    controller.shootTimer_ += ctx.deltaTime;
    if (controller.shootTimer_ >= 2.0f) {
        controller.shootTimer_ = 0.0f;
        controller.SpawnEnemyProjectile(EnemyProjectile::Type::kNormal, ctx);
    }
    controller.UpdateStepProjectiles(ctx, true);
    if (controller.coverSuccessCount_ >= 3) {
        controller.ChangeStepState(std::make_unique<SpecialAmmoStepState>(), ctx);
    }
}

void TutorialController::SpecialAmmoStepState::Update(TutorialController& controller, Context& ctx) {
    if (controller.specialSubPhase_ == SpecialSubPhase::kJamming) {
        if (controller.specialShotsFired_ < 2) {
            controller.shootTimer_ += ctx.deltaTime;
            if (controller.shootTimer_ >= 2.2f) {
                controller.shootTimer_ = 0.0f;
                controller.SpawnEnemyProjectile(EnemyProjectile::Type::kJamming, ctx);
                controller.specialShotsFired_++;
            }
        }
        controller.UpdateStepProjectiles(ctx, false);
        if (controller.specialShotsFired_ >= 2 && controller.specialShotsResolved_ >= 2 &&
            (!ctx.projectiles || ctx.projectiles->empty())) {
            // 工兵タイプ＋爆発弾フェーズへ切り替え
            controller.specialSubPhase_ = SpecialSubPhase::kBlast;
            controller.specialShotsFired_ = 0;
            controller.specialShotsResolved_ = 0;
            controller.shootTimer_ = 1.2f;
            if (ctx.playerController) {
                ctx.playerController->SetCanShoot(true);
                ctx.playerController->HealToFull();
            }
            controller.SetupTargets(ctx, kEngineerColor, 3, false, true, true, true);
        }
    } else {
        if (controller.specialShotsFired_ < 2) {
            controller.shootTimer_ += ctx.deltaTime;
            if (controller.shootTimer_ >= 2.8f) {
                controller.shootTimer_ = 0.0f;
                controller.SpawnEnemyProjectile(EnemyProjectile::Type::kBlast, ctx);
                controller.specialShotsFired_++;
            }
        }
        controller.UpdateStepProjectiles(ctx, false);
        if (controller.specialShotsFired_ >= 2 && controller.specialShotsResolved_ >= 2 &&
            (!ctx.projectiles || ctx.projectiles->empty())) {
            controller.ChangeStepState(std::make_unique<TimerStepState>(), ctx);
        }
    }
}

void TutorialController::TimerStepState::Update(TutorialController& controller, Context& ctx) {
    controller.timerCountdown_ -= ctx.deltaTime;
    if (controller.timerCountdown_ <= 0.0f) {
        controller.timerCountdown_ = 0.0f;
        controller.ChangeStepState(std::make_unique<CompletedStepState>(), ctx);
    }
}

std::unique_ptr<TutorialController::ITutorialStepState> TutorialController::CreateStepState(Step step) {
    switch (step) {
    case Step::kShootTarget:  return std::make_unique<ShootTargetStepState>();
    case Step::kAmmoDrop:     return std::make_unique<AmmoDropStepState>();
    case Step::kSwitchWeapon: return std::make_unique<SwitchWeaponStepState>();
    case Step::kReload:       return std::make_unique<ReloadStepState>();
    case Step::kCover:        return std::make_unique<CoverStepState>();
    case Step::kSpecialAmmo:  return std::make_unique<SpecialAmmoStepState>();
    case Step::kTimer:        return std::make_unique<TimerStepState>();
    case Step::kCompleted:
    default:
        return std::make_unique<CompletedStepState>();
    }
}

void TutorialController::ChangeStepState(std::unique_ptr<ITutorialStepState> nextState, Context& ctx) {
    shootTimer_ = 0.0f;
    recoverDelayTimer_ = -1.0f;
    if (ctx.projectiles) {
        ctx.projectiles->clear();
    }
    stepState_ = std::move(nextState);
    if (stepState_) {
        stepState_->OnEnter(*this, ctx);
    }
}

bool TutorialController::AreAllTargetsDown(const Context& ctx) {
    if (ctx.targets.empty()) return false;
    for (const auto& t : ctx.targets) {
        if (!t.isDown || !t.isDown()) {
            return false;
        }
    }
    return true;
}

void TutorialController::Start(Context& ctx) {
    isFinished_ = false;
    recoverDelayTimer_ = -1.0f;
    if (ctx.projectiles) {
        ctx.projectiles->clear();
    }
    if (ctx.playerController) {
        ctx.playerController->ResetState(true);
        ctx.playerController->SetInfiniteHandgunAmmo(true);
        ctx.playerController->SetCanShoot(true);
        ctx.playerController->ConsumeReloadCompleted();
    }
    EnterStep(Step::kShootTarget, ctx);
}

void TutorialController::EnterStep(Step nextStep, Context& ctx) {
    ChangeStepState(CreateStepState(nextStep), ctx);
}

void TutorialController::SetupTargets(Context& ctx, const Vector4& color, int maxHp,
                                      bool isElite, bool preventAutoRise, bool isInvincible, bool standUp) {
    for (auto& t : ctx.targets) {
        if (t.maxHp) *t.maxHp = maxHp;
        if (t.hp) *t.hp = maxHp;
        if (t.isElite) *t.isElite = isElite;
        if (t.preventAutoRise) *t.preventAutoRise = preventAutoRise;
        if (t.isInvincible) *t.isInvincible = isInvincible;
        if (t.setColor) t.setColor(color);
        if (standUp) {
            if (t.forceRise) t.forceRise();
        } else {
            if (t.forceFall) t.forceFall();
        }
    }
}

void TutorialController::OnTargetHit(int targetIndex, Context& ctx) {
    if (targetIndex < 0 || targetIndex >= static_cast<int>(ctx.targets.size())) {
        return;
    }
    auto& target = ctx.targets[targetIndex];
    if (!target.canBeShot || !target.canBeShot()) {
        return;
    }

    if (ctx.effectManager && target.object) {
        Vector3 hitPos = target.object->GetTranslate();
        hitPos.y += target.aabbSize.y * 0.5f;
        ctx.effectManager->EmitPlayerHit(hitPos);
    }

    if (target.isInvincible && *target.isInvincible) {
        return;
    }

    if (target.hp) {
        (*target.hp)--;
        if (*target.hp > 0) {
            return;
        }
    }

    // 撃破時処理
    if (stepState_) {
        stepState_->OnTargetKilled(*this, target, ctx);
    }

    if (target.isElite && *target.isElite && ctx.playerController && target.object) {
        ctx.playerController->OnEliteEnemyDefeated(target.object->GetTranslate());
    }

    if (target.forceFall) {
        target.forceFall();
    }
}

bool TutorialController::TryHitBlastProjectile(const Vector3& rayOrigin, const Vector3& rayDir, Context& ctx) {
    if (!stepState_) {
        return false;
    }
    return stepState_->TryHitBlastProjectile(*this, rayOrigin, rayDir, ctx);
}

void TutorialController::Update(Context& ctx) {
    // 直撃後の1メモリ回復遅延タイマー処理
    if (recoverDelayTimer_ >= 0.0f) {
        recoverDelayTimer_ -= ctx.deltaTime;
        if (recoverDelayTimer_ <= 0.0f) {
            recoverDelayTimer_ = -1.0f;
            if (ctx.playerController) {
                ctx.playerController->HealToFull();
            }
        }
    }

    if (stepState_) {
        stepState_->Update(*this, ctx);
    }
}

void TutorialController::SpawnEnemyProjectile(EnemyProjectile::Type type, Context& ctx) {
    if (ctx.targets.empty() || !ctx.projectiles) {
        return;
    }

    int chosenIdx = -1;
    for (size_t i = 0; i < ctx.targets.size(); ++i) {
        int idx = (nextShootTargetIdx_ + static_cast<int>(i)) % static_cast<int>(ctx.targets.size());
        if (ctx.targets[idx].object && ctx.targets[idx].canBeShot && ctx.targets[idx].canBeShot()) {
            chosenIdx = idx;
            break;
        }
    }
    if (chosenIdx == -1) {
        return;
    }
    nextShootTargetIdx_ = (chosenIdx + 1) % static_cast<int>(ctx.targets.size());

    Vector3 spawnPos = ctx.targets[chosenIdx].object->GetTranslate();
    spawnPos = Add(spawnPos, kTutorialShootOffset);
    Vector3 dir = Normalize(Subtract(ctx.playerBasePos, spawnPos));

    float speed = kTutorialNormalBulletSpeed;
    if (type == EnemyProjectile::Type::kJamming) {
        speed = kTutorialJammingBulletSpeed;
    } else if (type == EnemyProjectile::Type::kBlast) {
        speed = kTutorialBlastBulletSpeed;
    }

    auto projectile = EnemyProjectile::Create(type, spawnPos, Multiply(speed, dir));
    ctx.projectiles->push_back(std::move(projectile));
}

void TutorialController::UpdateStepProjectiles(Context& ctx, bool countCoverSuccess) {
    if (!ctx.projectiles) return;

    bool isCovering = ctx.playerController && ctx.playerController->IsCovering();

    for (auto& p : *ctx.projectiles) {
        if (!p || p->IsDead()) continue;
        p->Update();
        p->Update(0, ctx.camera);
        if (ctx.camera) {
            p->UpdateHpGauge(ctx.camera, 1280.0f, 720.0f);
        }

        Vector3 bPos = p->GetPosition();
        Vector3 toProj = Subtract(bPos, ctx.playerBasePos);

        if (isCovering) {
            // カバー中：プレイヤー位置を通過したか判定（ShootingWaveManager::ResolveProjectileHits 準拠）
            if (Dot(toProj, p->GetVelocity()) >= 0.0f) {
                if (p->IsExplosive()) {
                    // 爆発弾をカバーした際の爆風ダメージ・演出
                    if (ctx.triggerBlastRadialBlur) {
                        ctx.triggerBlastRadialBlur(0.04f);
                    }
                    if (ctx.triggerCameraShake) {
                        ctx.triggerCameraShake(0.30f, 0.35f);
                    }
                    ApplyTutorialDamageAndRecoverIfNeeded(ctx, kTutorialCoverBlastDamage);
                } else {
                    // 通常弾・ジャミング弾はカバーで防御成功
                    if (countCoverSuccess) {
                        coverSuccessCount_++;
                    }
                }

                p->Kill();
                if (stepState_) {
                    stepState_->OnProjectileResolved(*this);
                }
            }
        } else {
            // 非カバー中：プレイヤーカメラ位置への直撃判定
            Vector3 camPos = ctx.camera ? ctx.camera->GetTranslate() : ctx.playerBasePos;
            float dist = Length(Subtract(bPos, camPos));
            if (dist < 1.0f) {
                if (p->IsJamming()) {
                    if (ctx.triggerJammingNoise) {
                        ctx.triggerJammingNoise(2.5f);
                    }
                } else if (p->IsExplosive()) {
                    if (ctx.triggerBlastRadialBlur) {
                        ctx.triggerBlastRadialBlur(0.05f);
                    }
                    if (ctx.triggerCameraShake) {
                        ctx.triggerCameraShake(0.45f, 0.45f);
                    }
                    ApplyTutorialDamageAndRecoverIfNeeded(ctx, kTutorialDamageAmount);
                } else {
                    if (ctx.triggerCameraShake) {
                        ctx.triggerCameraShake(0.20f, 0.25f);
                    }
                    ApplyTutorialDamageAndRecoverIfNeeded(ctx, kTutorialDamageAmount);
                }

                p->Kill();
                if (stepState_) {
                    stepState_->OnProjectileResolved(*this);
                }
            } else if (Dot(toProj, p->GetVelocity()) >= 0.0f && Length(toProj) > 5.0f) {
                p->Kill();
                if (stepState_) {
                    stepState_->OnProjectileResolved(*this);
                }
            }
        }
    }

    ctx.projectiles->erase(
        std::remove_if(ctx.projectiles->begin(), ctx.projectiles->end(),
                       [](const std::unique_ptr<EnemyProjectile>& p) { return !p || p->IsDead(); }),
        ctx.projectiles->end());
}

void TutorialController::ApplyTutorialDamageAndRecoverIfNeeded(Context& ctx, int damage) {
    if (!ctx.playerController) return;

    int hp = ctx.playerController->GetHp();
    if (hp > kTutorialDamageAmount) {
        int clampedDamage = (std::min)(damage, hp - kTutorialDamageAmount);
        ctx.playerController->ApplyDamage(clampedDamage);
        if (ctx.triggerDamageGrayscale) {
            ctx.triggerDamageGrayscale();
        }
    }

    // 1メモリ（HP10）まで削れたら少し待って全回復させる
    if (ctx.playerController->GetHp() <= kTutorialDamageAmount && recoverDelayTimer_ < 0.0f) {
        recoverDelayTimer_ = 0.8f;
    }
}

float TutorialController::GetProgressValue() const {
    return static_cast<float>(static_cast<int>(GetCurrentStep()));
}

float TutorialController::GetDisplayTimer() const {
    return stepState_ ? stepState_->GetDisplayTimer(*this) : 0.0f;
}

const char* TutorialController::GetStepName() const {
    return stepState_ ? stepState_->GetStepName(*this) : "Unknown";
}

#ifdef USE_IMGUI
void TutorialController::ForceAdvanceStep(Context& ctx) {
    int next = static_cast<int>(GetCurrentStep()) + 1;
    if (next <= static_cast<int>(Step::kCompleted)) {
        EnterStep(static_cast<Step>(next), ctx);
    }
}
#endif
