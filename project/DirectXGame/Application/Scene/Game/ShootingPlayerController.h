#pragma once
#include "MathTypes.h"
#include "ShootingWaveManager.h"
#include "Sprite.h"
#include <memory>
#include <string>
#include <vector>

namespace AreneMikanEngine { class Camera; }
class ShootingEffectManager;

/// <summary>
/// シューティングシーンのプレイヤー状態（HP・無敵・カバー）・武器・弾薬・照準・関連UIを管理するクラス
/// </summary>
class ShootingPlayerController : public IShootingEventObserver {
public:
    enum class WeaponType {
        kHandgun,    // ハンドガン (9発マガジン、単発)
        kMachineGun  // マシンガン (60発マガジン、長押し連射)
    };

    static constexpr int kMaxHp = 30;
    static constexpr int kMaxAmmo = 9;
    static constexpr int kMaxMachineGunAmmo = 60;
    static constexpr int kEliteDropMachineGunAmmo = 20;
    static constexpr float kSectionJumpInvincibleDuration = 3.0f;
    static constexpr float kHandgunFireInterval = 0.2f;
    static constexpr float kMachineGunFireInterval = 0.1f;
    static constexpr float kReloadDuration = 0.5f;

    ShootingPlayerController() = default;
    ~ShootingPlayerController() = default;

    void Initialize(const std::string& crosshairPath);
    bool LoadBalanceConfig(const std::string& configPath = "Resources/Configs/shooting_balance.json");
    bool SaveBalanceConfig(const std::string& configPath = "Resources/Configs/shooting_balance.json") const;
    void Finalize();

    // 状態リセット
    void ResetState(bool resetMachineGunAmmo = true);
    void ResetAmmoUnitsLayout();
    void ResetCover();
    void SetForceCover(bool covering);

    // 毎フレーム更新
    void TickInvincibleTimer(float deltaTime);
    void UpdateCoverAndWeapon(bool isDemoMode, bool demoIsCovering, AreneMikanEngine::Camera* camera, ShootingEffectManager* effectManager);
    void UpdateCrosshair(AreneMikanEngine::Vector2 mousePos, bool isAiming);
    void FadeCrosshair(float remainAlpha);
    bool TryFire(bool isDemoMode, bool demoShootTriggered);
    void UpdateUI(const AreneMikanEngine::Camera& camera, float clientWidth, float clientHeight);

    // イベント・ダメージ
    bool ApplyDamage(int damage);
    void HealToFull() { hp_ = kMaxHp; }
    void OnEliteEnemyDefeated(const AreneMikanEngine::Vector3& worldPos) override;

    // 描画
    void DrawAmmoAndWeaponUI();
    void DrawDropEffects();
    void ClearDropEffects();
    void DrawCrosshair();

    // 状態取得・設定
    int GetHp() const { return hp_; }
    int GetMaxHp() const { return kMaxHp; }
    int GetMaxAmmo() const { return kMaxAmmo; }
    int GetMaxMachineGunAmmo() const { return kMaxMachineGunAmmo; }
    bool IsCovering() const { return isCovering_; }
    bool IsForceInvincible(bool isAutoClearing) const {
        return isAutoClearing || isDebugInvincible_ || sectionJumpInvincibleTimer_ > 0.0f;
    }
    bool IsInvincible(bool isAutoClearing) const;
    WeaponType GetCurrentWeapon() const { return activeWeapon_ ? activeWeapon_->GetType() : WeaponType::kHandgun; }
    void SetCurrentWeapon(WeaponType weapon);
    int GetAmmo() const { return handgunWeapon_ ? handgunWeapon_->GetAmmo() : 0; }
    int GetMachineGunAmmo() const { return machineGunWeapon_ ? machineGunWeapon_->GetAmmo() : 0; }
    void SetHandgunAmmo(int ammo);
    void SetMachineGunAmmo(int ammo);
    void SetInfiniteHandgunAmmo(bool infinite) { isInfiniteHandgunAmmo_ = infinite; }
    void SetCanShoot(bool canShoot) { canShoot_ = canShoot; }
    bool ConsumeReloadCompleted();
    void ApplyUiAlpha(float alpha);
    bool HasCurrentWeaponAmmo() const;
    float GetEyeHeight() const { return eyeHeight_; }
    float GetCoverYOffset() const { return coverYOffset_; }
    void SetSectionJumpInvincible(float duration) { sectionJumpInvincibleTimer_ = duration; }

#ifdef USE_IMGUI
    void UpdateGlobalDebugImGui();
    void UpdateCoverImGui(bool isAutoClearing);
    void UpdateStatusImGui();
    void UpdateWeaponLayoutImGui();
#endif // USE_IMGUI

private:
    struct CrosshairSpriteSettings {
        AreneMikanEngine::Vector4 colorAim;
        AreneMikanEngine::Vector4 colorNoAim;
    };

    struct MachineGunAmmoDropEffect {
        AreneMikanEngine::Vector3 baseWorldPos;
        float timer = 0.0f;
        std::unique_ptr<AreneMikanEngine::Sprite> sprite;
        bool isVisible = false;
        AreneMikanEngine::Vector2 absorbStartScreenPos = { 0.0f, 0.0f };
        bool hasAbsorbStartPos = false;
    };

    // プレイヤー・無敵・カバー状態
    int hp_ = kMaxHp;
    bool isCovering_ = false;
    float eyeHeight_ = 1.4f;
    float coverDepth_ = -0.7f;
    float coverEasingSpeed_ = 0.15f;
    float coverYOffset_ = 0.0f;
    float coverYTarget_ = -0.55f;
    bool isDebugInfiniteAmmo_ = false;
    bool isDebugInvincible_ = false;
    bool isInfiniteHandgunAmmo_ = false;
    bool canShoot_ = true;
    bool reloadCompletedFlag_ = false;
    float sectionJumpInvincibleTimer_ = 0.0f;

    // 武器抽象インターフェース（内部実装詳細としてカプセル化）
    class IWeapon {
    public:
        virtual ~IWeapon() = default;
        virtual WeaponType GetType() const = 0;
        virtual const char* GetName() const = 0;
        virtual int GetAmmo() const = 0;
        virtual int GetMaxAmmo() const = 0;
        virtual void SetAmmo(int ammo) = 0;
        virtual void AddAmmo(int amount) = 0;
        virtual float GetFireInterval() const = 0;
        virtual bool WantsFireInput(bool isDemoMode, bool demoShootTriggered) const = 0;
        virtual bool TryConsumeShot(bool isInfiniteAmmo) = 0;
        virtual void UpdateAmmoUI(const std::vector<std::unique_ptr<AreneMikanEngine::Sprite>>& ammoUnits,
                                  std::vector<float>& currentX,
                                  std::vector<float>& targetX,
                                  const std::vector<std::unique_ptr<AreneMikanEngine::Sprite>>& mgAmmoUnits,
                                  std::vector<float>& mgCurrentX,
                                  std::vector<float>& mgTargetX) const = 0;
        virtual void DrawAmmoUI(const std::vector<std::unique_ptr<AreneMikanEngine::Sprite>>& ammoUnits,
                                const std::vector<std::unique_ptr<AreneMikanEngine::Sprite>>& mgAmmoUnits) const = 0;
        virtual const AreneMikanEngine::Vector2& GetCursorTargetPos(const AreneMikanEngine::Vector2& handgunPos,
                                                  const AreneMikanEngine::Vector2& machineGunPos) const = 0;
    };
    class DataDrivenWeapon;

    // 武器・弾薬状態
    std::unique_ptr<IWeapon> handgunWeapon_;
    std::unique_ptr<IWeapon> machineGunWeapon_;
    IWeapon* activeWeapon_ = nullptr;
    float shootCooldownTimer_ = 0.0f;
    float reloadTimer_ = 0.0f;
    int lastReloadCount_ = 0;
    float ammoGetEffectTimer_ = 0.0f;

    // 照準スプライト
    std::unique_ptr<AreneMikanEngine::Sprite> crosshair_;
    CrosshairSpriteSettings crosshairSettings_ = {
        { 1.0f, 0.0f, 0.0f, 1.0f },
        { 0.0f, 1.0f, 0.0f, 0.4f }
    };

    // 弾薬UI
    std::unique_ptr<AreneMikanEngine::Sprite> ammoBg_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> ammoUnits_;
    std::vector<float> ammoCurrentX_;
    std::vector<float> ammoTargetX_;
    std::vector<std::unique_ptr<AreneMikanEngine::Sprite>> mgAmmoUnits_;
    std::vector<float> mgAmmoCurrentX_;
    std::vector<float> mgAmmoTargetX_;

    // 武器選択UI
    std::unique_ptr<AreneMikanEngine::Sprite> weaponBg_;
    std::unique_ptr<AreneMikanEngine::Sprite> weaponSelectCursor_;
    std::unique_ptr<AreneMikanEngine::Sprite> weaponHandgunIcon_;
    std::unique_ptr<AreneMikanEngine::Sprite> weaponMachineGunIcon_;
    std::unique_ptr<AreneMikanEngine::Sprite> weaponMachineGunAmmoGetIcon_;
    AreneMikanEngine::Vector2 weaponBgPos_ = { 640.0f, 665.0f };
    AreneMikanEngine::Vector2 weaponBgSize_ = { 220.0f, 90.0f };
    AreneMikanEngine::Vector2 weaponHandgunPos_ = { 585.0f, 665.0f };
    AreneMikanEngine::Vector2 weaponMachineGunPos_ = { 695.0f, 665.0f };
    AreneMikanEngine::Vector2 weaponIconSize_ = { 80.0f, 40.0f };
    AreneMikanEngine::Vector2 weaponCursorSize_ = { 76.0f, 76.0f };

    // 弾丸ドロップ演出
    std::vector<MachineGunAmmoDropEffect> ammoDropEffects_;
};
