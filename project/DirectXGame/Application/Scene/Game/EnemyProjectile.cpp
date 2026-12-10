#include "EnemyProjectile.h"
#include "Camera.h"
#include "ModelManager.h"
#include "Model.h"
#include "Particle/ParticleManager.h"
#include "MathUtils.h"
#include "MatrixGenerators.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace {
    // 進行方向ベクトルとロール角(ライフリング)から、シリンダーのローカルY軸(円筒軸)を進行方向に向けたオイラー角(XYZ)を算出
    Vector3 CalculateTrailRotation(const Vector3& dir, float rollAngle) {
        Vector3 Y_axis = dir;
        Vector3 ref = (std::abs(dir.y) < 0.99f) ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(1.0f, 0.0f, 0.0f);

        Vector3 X_base = MathUtils::Normalize(MathUtils::Cross(Y_axis, ref));
        Vector3 Z_base = MathUtils::Normalize(MathUtils::Cross(X_base, Y_axis));

        // 進行方向軸周りのライフリング回転を適用
        float cosR = std::cos(rollAngle);
        float sinR = std::sin(rollAngle);
        Vector3 X_final = MathUtils::Add(MathUtils::Multiply(cosR, X_base), MathUtils::Multiply(sinR, Z_base));
        Vector3 Z_final = MathUtils::Add(MathUtils::Multiply(-sinR, X_base), MathUtils::Multiply(cosR, Z_base));

        // 回転行列 R (行0: X, 行1: Y, 行2: Z)
        Matrix4x4 m = MathGenerators::MakeIdentity4x4();
        m.m[0][0] = X_final.x; m.m[0][1] = X_final.y; m.m[0][2] = X_final.z;
        m.m[1][0] = Y_axis.x;  m.m[1][1] = Y_axis.y;  m.m[1][2] = Y_axis.z;
        m.m[2][0] = Z_final.x; m.m[2][1] = Z_final.y; m.m[2][2] = Z_final.z;

        // MakeRotateXYZMatrix(rot) = Rx * (Ry * Rz) に対応するオイラー角の抽出
        Vector3 rot = { 0.0f, 0.0f, 0.0f };
        if (m.m[0][2] < 0.9999f) {
            if (m.m[0][2] > -0.9999f) {
                rot.y = std::asin(-std::clamp(m.m[0][2], -1.0f, 1.0f));
                rot.x = std::atan2(m.m[1][2], m.m[2][2]);
                rot.z = std::atan2(m.m[0][1], m.m[0][0]);
            } else {
                rot.y = 1.5707963f; // pi/2
                rot.x = -std::atan2(-m.m[1][0], m.m[1][1]);
                rot.z = 0.0f;
            }
        } else {
            rot.y = -1.5707963f; // -pi/2
            rot.x = std::atan2(-m.m[1][0], m.m[1][1]);
            rot.z = 0.0f;
        }
        return rot;
    }

    struct ProjectileSpec {
        EnemyProjectile::Type type;
        float radius;
        int maxHp;
        bool useCustomColor;
        Vector4 customColor;
        const char* trailEffectName;
        Vector3 trailScale;
        Vector4 trailColor;
        float trailDuration;
    };

    constexpr std::array<ProjectileSpec, 3> kProjectileSpecs = {{
        {
            EnemyProjectile::Type::Normal,
            0.5f, 1,
            false, { 1.0f, 1.0f, 1.0f, 1.0f },
            "BulletTrail_Normal", { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 0.85f }, 0.25f
        },
        {
            EnemyProjectile::Type::Blast,
            0.7f, 5,
            true, { 1.0f, 0.8f, 0.0f, 1.0f },
            "BulletTrail_Blast", { 1.3f, 1.3f, 1.3f }, { 1.0f, 0.75f, 0.1f, 0.9f }, 0.35f
        },
        {
            EnemyProjectile::Type::Jamming,
            0.5f, 1,
            true, { 0.0f, 0.5f, 1.0f, 1.0f },
            "BulletTrail_Jamming", { 1.0f, 1.0f, 1.0f }, { 0.1f, 0.65f, 1.0f, 0.9f }, 0.25f
        },
    }};

    const ProjectileSpec& FindProjectileSpec(EnemyProjectile::Type type) {
        for (const auto& spec : kProjectileSpecs) {
            if (spec.type == type) {
                return spec;
            }
        }
        return kProjectileSpecs[0];
    }
} // namespace

// =========================================================================
// EnemyProjectile（基底）
// =========================================================================
std::unique_ptr<EnemyProjectile> EnemyProjectile::Create(Type type, const Vector3& position, const Vector3& velocity) {
    std::unique_ptr<EnemyProjectile> projectile;
    switch (type) {
    case Type::Blast:
        projectile = std::make_unique<BlastEnemyProjectile>();
        break;
    case Type::Jamming:
        projectile = std::make_unique<JammingEnemyProjectile>();
        break;
    case Type::Normal:
    default:
        projectile = std::make_unique<NormalEnemyProjectile>();
        break;
    }
    projectile->Initialize(position, velocity);
    return projectile;
}

void EnemyProjectile::Initialize(const Vector3& position, const Vector3& velocity) {
    position_ = position;
    velocity_ = velocity;
    isDead_ = false;
    isHitShot_ = true;
    trailRotation_ = 0.0f;

    object_ = std::make_unique<Object3d>();
    object_->Initialize();

    SetupVisualAndStats();
    ApplyTransformFromVelocity();
}

void EnemyProjectile::Reset(const Vector3& position, const Vector3& velocity) {
    position_ = position;
    velocity_ = velocity;
    hp_ = maxHp_;
    isDead_ = false;
    isHitShot_ = true;
    trailRotation_ = 0.0f;
    ApplyTransformFromVelocity();
}

void EnemyProjectile::ApplyTransformFromVelocity() {
    if (!object_) return;
    object_->SetTranslate(position_);
    object_->SetScale({radius_, radius_, radius_});
    float speed = MathUtils::Length(velocity_);
    if (speed > 0.0001f) {
        Vector3 dir = MathUtils::Normalize(velocity_);
        // 水平方向(Y軸回転)と上下方向(X軸回転)を算出
        float yaw = std::atan2(-dir.x, -dir.z);
        float xzLen = std::sqrt(dir.x * dir.x + dir.z * dir.z);
        float pitch = std::atan2(dir.y, xzLen);
        object_->SetRotation({ pitch, yaw, 0.0f });
    }
}

void EnemyProjectile::Update() {
    position_.x += velocity_.x;
    position_.y += velocity_.y;
    position_.z += velocity_.z;

    object_->SetTranslate(position_);
    // デフォルトのUpdate(全ビューをcamera_で更新)
    object_->Update();

    // 進行方向に対して垂直なライフリング半円トレイルを発生
    if (!isDead_) {
        float speed = MathUtils::Length(velocity_);
        if (speed > 0.0001f) {
            Vector3 dir = MathUtils::Normalize(velocity_);

            // ライフリング回転角を進める (毎フレーム約35度 = 0.6 rad ずつ回転)
            trailRotation_ += 0.6f;
            if (trailRotation_ > 6.2831853f) {
                trailRotation_ -= 6.2831853f;
            }

            // 進行方向に対して垂直なシリンダー半円の回転オイラー角を計算
            Vector3 rot = CalculateTrailRotation(dir, trailRotation_);

            // 弾の後方座標にトレイルを発生
            Vector3 trailPos = MathUtils::Subtract(position_, MathUtils::Multiply(radius_ * 0.4f, dir));
            EmitTrailEffect(trailPos, rot);
        }
    }
}

void EnemyProjectile::Update(uint32_t viewIndex, Camera* camera) {
    // 位置などはUpdate()で更新済みなので、行列だけ再計算
    object_->Update(viewIndex, camera);
}

void EnemyProjectile::Draw(uint32_t viewIndex) {
    object_->Draw(viewIndex);
}

bool EnemyProjectile::ApplyDamage(int damage) {
    hp_ -= damage;
    if (hp_ <= 0) {
        hp_ = 0;
        isDead_ = true;
        return true; // 破壊された
    }
    return false; // 耐久値残存
}

void EnemyProjectile::ConfigureStats(float radius, int maxHp) {
    radius_ = radius;
    maxHp_ = maxHp;
    hp_ = maxHp;
}

void EnemyProjectile::SetSharedModel() {
    if (object_) {
        object_->SetModel(bulletModelPath_);
    }
}

void EnemyProjectile::CreateCustomColoredModel(const Vector4& color) {
    customModel_ = std::make_unique<Model>();
    customModel_->Initialize(bulletModelDirectory_, bulletModelPath_);
    customModel_->SetColor(color);
    if (object_) {
        object_->SetModel(customModel_.get());
    }
}

void EnemyProjectile::SetupVisualAndStats() {
    const ProjectileSpec& spec = FindProjectileSpec(GetType());
    ConfigureStats(spec.radius, spec.maxHp);
    if (spec.useCustomColor) {
        CreateCustomColoredModel(spec.customColor);
    } else {
        SetSharedModel();
    }
}

void EnemyProjectile::EmitTrailEffect(const Vector3& trailPos, const Vector3& rot) const {
    const ProjectileSpec& spec = FindProjectileSpec(GetType());
    ParticleManager::GetInstance()->EmitCustom(
        spec.trailEffectName, trailPos, rot, spec.trailScale, spec.trailColor, spec.trailDuration);
}

// =========================================================================
// BlastEnemyProjectile
// =========================================================================
void BlastEnemyProjectile::SetupVisualAndStats() {
    EnemyProjectile::SetupVisualAndStats();
    damageBarRatio_ = 1.0f;
    isHpGaugeVisible_ = false;

    hpBgSprite_ = std::make_unique<Sprite>();
    hpBgSprite_->Initialize("white.png");
    hpBgSprite_->SetAnchorPoint({0.0f, 0.5f});
    hpBgSprite_->SetColor({0.08f, 0.08f, 0.08f, 0.85f});

    hpDamageSprite_ = std::make_unique<Sprite>();
    hpDamageSprite_->Initialize("white.png");
    hpDamageSprite_->SetAnchorPoint({0.0f, 0.5f});
    hpDamageSprite_->SetColor({1.0f, 0.2f, 0.1f, 0.9f});

    hpFillSprite_ = std::make_unique<Sprite>();
    hpFillSprite_->Initialize("white.png");
    hpFillSprite_->SetAnchorPoint({0.0f, 0.5f});
    hpFillSprite_->SetColor({1.0f, 0.85f, 0.1f, 1.0f});

    hpFrameSprite_ = std::make_unique<Sprite>();
    hpFrameSprite_->Initialize("ui/enemyHpFrame.png");
    hpFrameSprite_->SetAnchorPoint({0.5f, 0.5f});
    hpFrameSprite_->SetScale({70.0f, 14.0f});
}

bool BlastEnemyProjectile::ApplyDamage(int damage) {
    if (EnemyProjectile::ApplyDamage(damage)) {
        isHpGaugeVisible_ = false;
        return true;
    }
    return false;
}

void BlastEnemyProjectile::Reset(const Vector3& position, const Vector3& velocity) {
    EnemyProjectile::Reset(position, velocity);
    damageBarRatio_ = 1.0f;
    isHpGaugeVisible_ = false;
}

void BlastEnemyProjectile::UpdateHpGauge(Camera* camera, float clientWidth, float clientHeight) {
    isHpGaugeVisible_ = false;
    // 生存中 かつ 一度でもダメージを受けている（hp < maxHp）場合のみ表示
    if (IsDead() || !camera || GetMaxHp() <= 1 || GetHp() >= GetMaxHp()) {
        return;
    }

    Vector3 camPos = camera->GetTranslate();
    Vector3 camRot = camera->GetRotate();
    Vector3 camForward = {
        std::cos(camRot.x) * std::sin(camRot.y),
        -std::sin(camRot.x),
        std::cos(camRot.x) * std::cos(camRot.y)
    };

    // ランチャー弾の上部ワールド座標（中心からY+0.9m上）
    Vector3 headWorldPos = MathUtils::Add(GetPosition(), {0.0f, 0.9f, 0.0f});
    Vector3 toHead = MathUtils::Subtract(headWorldPos, camPos);
    if (MathUtils::Dot(toHead, camForward) <= 0.1f) {
        return;
    }

    Matrix4x4 vp = camera->GetViewProjectionMatrix();
    Vector3 ndc = MathUtils::TransformPoint(headWorldPos, vp);
    if (ndc.z < 0.0f || ndc.z > 1.0f) {
        return;
    }

    float screenX = (ndc.x * 0.5f + 0.5f) * clientWidth;
    float screenY = (1.0f - (ndc.y * 0.5f + 0.5f)) * clientHeight;

    // 目標HP比率と赤残像バーのイージング追従
    float targetRatio = static_cast<float>(GetHp()) / static_cast<float>(GetMaxHp());
    if (targetRatio < 0.0f) targetRatio = 0.0f;
    if (damageBarRatio_ > targetRatio) {
        damageBarRatio_ -= (damageBarRatio_ - targetRatio) * 0.12f;
        if (damageBarRatio_ - targetRatio < 0.005f) {
            damageBarRatio_ = targetRatio;
        }
    } else {
        damageBarRatio_ = targetRatio;
    }

    const float kBarFullWidth = 62.0f;
    const float kBarHeight = 7.0f;
    float barLeftX = screenX - kBarFullWidth * 0.5f;

    if (hpBgSprite_) {
        hpBgSprite_->SetTranslate({barLeftX, screenY});
        hpBgSprite_->SetScale({kBarFullWidth, kBarHeight});
        hpBgSprite_->Update();
    }
    if (hpDamageSprite_) {
        hpDamageSprite_->SetTranslate({barLeftX, screenY});
        hpDamageSprite_->SetScale({kBarFullWidth * damageBarRatio_, kBarHeight});
        hpDamageSprite_->Update();
    }
    if (hpFillSprite_) {
        hpFillSprite_->SetTranslate({barLeftX, screenY});
        hpFillSprite_->SetScale({kBarFullWidth * targetRatio, kBarHeight});
        if (targetRatio <= 0.4f) {
            hpFillSprite_->SetColor({1.0f, 0.35f, 0.1f, 1.0f});
        } else {
            hpFillSprite_->SetColor({1.0f, 0.85f, 0.1f, 1.0f});
        }
        hpFillSprite_->Update();
    }
    if (hpFrameSprite_) {
        hpFrameSprite_->SetTranslate({screenX, screenY});
        hpFrameSprite_->SetScale({70.0f, 14.0f});
        hpFrameSprite_->Update();
    }

    isHpGaugeVisible_ = true;
}

void BlastEnemyProjectile::DrawHpGauge() {
    if (!isHpGaugeVisible_) {
        return;
    }
    if (hpBgSprite_) hpBgSprite_->Draw();
    if (hpDamageSprite_) hpDamageSprite_->Draw();
    if (hpFillSprite_) hpFillSprite_->Draw();
    if (hpFrameSprite_) hpFrameSprite_->Draw();
}
