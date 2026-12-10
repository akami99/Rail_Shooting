#pragma once
#include "MathTypes.h"
#include "Sprite.h"
#include <memory>

namespace AreneMikanEngine { class Camera; }

/// <summary>
/// シューティングシーンのデモプレイAI（照準・射撃・カバー・武器切替・案内UI）を管理するクラス
/// </summary>
class ShootingDemoAI {
public:
    enum class BattleMode {
        kPlaying,
        kSwarmBattle,
        kGameOver,
        kOther
    };

    struct Context {
        BattleMode mode = BattleMode::kOther;
        const AreneMikanEngine::Camera* camera = nullptr;
        float gameTimer = 0.0f;
        bool isCovering = false;
        int playerHp = 0;
        int directDamage = 10;
        int ammo = 0;
        int maxAmmo = 9;
        int machineGunAmmo = 0;
        bool isMachineGun = false;
        float reloadDuration = 0.5f;
        float machineGunFireInterval = 0.1f;

        // Playing用ターゲット情報
        bool hasTargetEnemy = false;
        AreneMikanEngine::Vector3 targetEnemyPos{};
        bool hasTargetBlastProj = false;
        AreneMikanEngine::Vector3 targetBlastProjPos{};
        float minBlastProjDist = 99999.0f;
        bool hasIncomingNormalProj = false;

        // SwarmBattle用ターゲット情報
        int bossPhase = 1;
        bool hasSwarmTarget = false;
        AreneMikanEngine::Vector3 swarmTargetPos{};

        // GameOver用
        AreneMikanEngine::Vector2 retryPos{ 300.0f, 360.0f };
        AreneMikanEngine::Vector2 titlePos{ 980.0f, 360.0f };
    };

    ShootingDemoAI() = default;
    ~ShootingDemoAI() = default;

    void Initialize();
    void Update(const Context& ctx);
    void DrawUI();

    const AreneMikanEngine::Vector2& GetMousePos() const { return mousePos_; }
    bool IsCovering() const { return isCovering_; }
    bool IsShootTriggered() const { return isShootTriggered_; }
    bool WantsSwitchToHandgun() const { return wantsSwitchToHandgun_; }
    bool WantsSwitchToMachineGun() const { return wantsSwitchToMachineGun_; }

private:
    AreneMikanEngine::Vector2 WorldToScreen(const AreneMikanEngine::Vector3& worldPos, const AreneMikanEngine::Camera* camera) const;
    void UpdateWeaponRotation(const Context& ctx, bool& isMachineGun);

private:
    std::unique_ptr<AreneMikanEngine::Sprite> pressSpaceSprite_;
    float blinkTimer_ = 0.0f;
    AreneMikanEngine::Vector2 mousePos_ = { 640.0f, 360.0f };
    bool isCovering_ = false;
    bool isShootTriggered_ = false;
    bool wantsSwitchToHandgun_ = false;
    bool wantsSwitchToMachineGun_ = false;
    float shootCooldown_ = 0.0f;
    float swarmBattleTimer_ = 0.0f;
    float minCoverTimer_ = 0.0f;
    float groundShootTimer_ = 0.0f;
    float groundShootCooldown_ = 3.0f;
    float machineGunTimer_ = 0.0f;
    float handgunTimer_ = 5.0f;
    bool needHandgunReload_ = false;
};
