#include "TutorialController.h"
#include "Camera.h"
#include "MathUtils.h"
#include "Object3d.h"
#include "Game/ShootingEffectManager.h"
#include "Game/ShootingPlayerController.h"
#include <algorithm>
#include <cmath>
#include <limits>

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
    EnterStep(Step::ShootTarget, ctx);
}

void TutorialController::EnterStep(Step nextStep, Context& ctx) {
    currentStep_ = nextStep;
    shootTimer_ = 0.0f;
    recoverDelayTimer_ = -1.0f;

    if (ctx.projectiles) {
        ctx.projectiles->clear();
    }

    switch (currentStep_) {
    case Step::ShootTarget:
        if (ctx.playerController) {
            ctx.playerController->SetCurrentWeapon(ShootingPlayerController::WeaponType::Handgun);
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
        }
        SetupTargets(ctx, kNormalColor, 1, false, true, false, true);
        break;

    case Step::AmmoDrop:
        if (ctx.playerController) {
            ctx.playerController->SetCurrentWeapon(ShootingPlayerController::WeaponType::Handgun);
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
        }
        SetupTargets(ctx, kEliteColor, 3, true, true, false, true);
        break;

    case Step::SwitchWeapon:
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
            if (ctx.playerController->GetMachineGunAmmo() <= 0) {
                ctx.playerController->SetMachineGunAmmo(ShootingPlayerController::kEliteDropMachineGunAmmo);
            }
        }
        SetupTargets(ctx, kEliteColor, 3, true, false, false, true);
        break;

    case Step::Reload:
        if (ctx.playerController) {
            ctx.playerController->SetCurrentWeapon(ShootingPlayerController::WeaponType::Handgun);
            ctx.playerController->SetInfiniteHandgunAmmo(false);
            ctx.playerController->SetHandgunAmmo(2);
            ctx.playerController->SetCanShoot(true);
            ctx.playerController->ConsumeReloadCompleted();
        }
        // リロードに集中できるよう的は伏せたままにする
        SetupTargets(ctx, kNormalColor, 1, false, true, true, false);
        break;

    case Step::Cover:
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(false);
            ctx.playerController->HealToFull();
        }
        coverSuccessCount_ = 0;
        shootTimer_ = 1.2f;
        SetupTargets(ctx, kNormalColor, 1, false, true, true, true);
        break;

    case Step::SpecialAmmo:
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(false);
            ctx.playerController->HealToFull();
        }
        specialSubPhase_ = SpecialSubPhase::Jamming;
        specialShotsFired_ = 0;
        specialShotsResolved_ = 0;
        shootTimer_ = 1.2f;
        SetupTargets(ctx, kNormalColor, 1, false, true, true, true);
        break;

    case Step::Timer:
        if (ctx.playerController) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            ctx.playerController->SetCanShoot(true);
            ctx.playerController->HealToFull();
        }
        timerCountdown_ = 5.0f;
        SetupTargets(ctx, kNormalColor, 1, false, true, true, true);
        break;

    case Step::Completed:
        isFinished_ = true;
        break;
    }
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
    if (currentStep_ == Step::SwitchWeapon && ctx.playerController) {
        // 武器がマシンガンかどうかで復活するか変更
        bool isMachineGun = (ctx.playerController->GetCurrentWeapon() == ShootingPlayerController::WeaponType::MachineGun);
        if (target.preventAutoRise) {
            *target.preventAutoRise = isMachineGun;
        }
    }

    if (target.isElite && *target.isElite && ctx.playerController && target.object) {
        ctx.playerController->OnEliteEnemyDefeated(target.object->GetTranslate());
    }

    if (target.forceFall) {
        target.forceFall();
    }
}

bool TutorialController::TryHitBlastProjectile(const Vector3& rayOrigin, const Vector3& rayDir, Context& ctx) {
    if (currentStep_ != Step::SpecialAmmo || specialSubPhase_ != SpecialSubPhase::Blast || !ctx.projectiles) {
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
        specialShotsResolved_++;
    } else if (ctx.effectManager) {
        ctx.effectManager->EmitAmmoSpark(pPos, 6);
    }
    return true;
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

    auto allTargetsDown = [&]() {
        if (ctx.targets.empty()) return false;
        for (const auto& t : ctx.targets) {
            if (!t.isDown || !t.isDown()) {
                return false;
            }
        }
        return true;
    };

    switch (currentStep_) {
    case Step::ShootTarget:
        if (allTargetsDown()) {
            EnterStep(Step::AmmoDrop, ctx);
        }
        break;

    case Step::AmmoDrop:
        if (allTargetsDown()) {
            EnterStep(Step::SwitchWeapon, ctx);
        }
        break;

    case Step::SwitchWeapon:
        // ハンドガンで倒された的は自動復帰するので、復活した際にHPをリセットする
        for (auto& t : ctx.targets) {
            if (t.canBeShot && t.canBeShot() && t.hp && t.maxHp && *t.hp <= 0) {
                *t.hp = *t.maxHp;
            }
        }
        if (allTargetsDown()) {
            bool allNonRespawn = true;
            for (const auto& t : ctx.targets) {
                if (!t.preventAutoRise || !(*t.preventAutoRise)) {
                    allNonRespawn = false;
                    break;
                }
            }
            if (allNonRespawn) {
                EnterStep(Step::Reload, ctx);
            }
        }
        break;

    case Step::Reload:
        if (ctx.playerController && ctx.playerController->ConsumeReloadCompleted()) {
            ctx.playerController->SetInfiniteHandgunAmmo(true);
            EnterStep(Step::Cover, ctx);
        }
        break;

    case Step::Cover:
        shootTimer_ += ctx.deltaTime;
        if (shootTimer_ >= 2.0f) {
            shootTimer_ = 0.0f;
            SpawnEnemyProjectile(EnemyProjectile::Type::Normal, ctx);
        }
        UpdateStepProjectiles(ctx, true);
        if (coverSuccessCount_ >= 3) {
            EnterStep(Step::SpecialAmmo, ctx);
        }
        break;

    case Step::SpecialAmmo:
        if (specialSubPhase_ == SpecialSubPhase::Jamming) {
            if (specialShotsFired_ < 2) {
                shootTimer_ += ctx.deltaTime;
                if (shootTimer_ >= 2.2f) {
                    shootTimer_ = 0.0f;
                    SpawnEnemyProjectile(EnemyProjectile::Type::Jamming, ctx);
                    specialShotsFired_++;
                }
            }
            UpdateStepProjectiles(ctx, false);
            if (specialShotsFired_ >= 2 && specialShotsResolved_ >= 2 &&
                (!ctx.projectiles || ctx.projectiles->empty())) {
                // 工兵タイプ＋爆発弾フェーズへ切り替え
                specialSubPhase_ = SpecialSubPhase::Blast;
                specialShotsFired_ = 0;
                specialShotsResolved_ = 0;
                shootTimer_ = 1.2f;
                if (ctx.playerController) {
                    ctx.playerController->SetCanShoot(true);
                    ctx.playerController->HealToFull();
                }
                SetupTargets(ctx, kEngineerColor, 3, false, true, true, true);
            }
        } else {
            if (specialShotsFired_ < 2) {
                shootTimer_ += ctx.deltaTime;
                if (shootTimer_ >= 2.8f) {
                    shootTimer_ = 0.0f;
                    SpawnEnemyProjectile(EnemyProjectile::Type::Blast, ctx);
                    specialShotsFired_++;
                }
            }
            UpdateStepProjectiles(ctx, false);
            if (specialShotsFired_ >= 2 && specialShotsResolved_ >= 2 &&
                (!ctx.projectiles || ctx.projectiles->empty())) {
                EnterStep(Step::Timer, ctx);
            }
        }
        break;

    case Step::Timer:
        timerCountdown_ -= ctx.deltaTime;
        if (timerCountdown_ <= 0.0f) {
            timerCountdown_ = 0.0f;
            EnterStep(Step::Completed, ctx);
        }
        break;

    case Step::Completed:
        break;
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
    if (type == EnemyProjectile::Type::Jamming) {
        speed = kTutorialJammingBulletSpeed;
    } else if (type == EnemyProjectile::Type::Blast) {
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
                if (currentStep_ == Step::SpecialAmmo) {
                    specialShotsResolved_++;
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
                if (currentStep_ == Step::SpecialAmmo) {
                    specialShotsResolved_++;
                }
            } else if (Dot(toProj, p->GetVelocity()) >= 0.0f && Length(toProj) > 5.0f) {
                p->Kill();
                if (currentStep_ == Step::SpecialAmmo) {
                    specialShotsResolved_++;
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
    return static_cast<float>(static_cast<int>(currentStep_));
}

float TutorialController::GetDisplayTimer() const {
    if (currentStep_ == Step::Timer) {
        return timerCountdown_;
    }
    return 0.0f;
}

const char* TutorialController::GetStepName() const {
    switch (currentStep_) {
    case Step::ShootTarget:  return "1. Shoot Targets";
    case Step::AmmoDrop:     return "2. Ammo Drop (Elite)";
    case Step::SwitchWeapon: return "3. Switch Weapon (MachineGun)";
    case Step::Reload:       return "4. Cover Reload";
    case Step::Cover:        return "5. Cover (3 times)";
    case Step::SpecialAmmo:  return (specialSubPhase_ == SpecialSubPhase::Jamming) ? "6a. Jamming Shot" : "6b. Explosive Shot";
    case Step::Timer:        return "7. Timer Countdown";
    case Step::Completed:    return "Completed";
    }
    return "Unknown";
}

#ifdef USE_IMGUI
void TutorialController::ForceAdvanceStep(Context& ctx) {
    int next = static_cast<int>(currentStep_) + 1;
    if (next <= static_cast<int>(Step::Completed)) {
        EnterStep(static_cast<Step>(next), ctx);
    }
}
#endif
