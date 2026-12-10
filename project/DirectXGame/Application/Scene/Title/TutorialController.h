#pragma once
#include "MathTypes.h"
#include "Game/EnemyProjectile.h"
#include <functional>
#include <memory>
#include <vector>

namespace AreneMikanEngine { class Camera; }
namespace AreneMikanEngine { class Object3d; }
class ShootingEffectManager;
class ShootingPlayerController;

/// <summary>
/// タイトルシーン内のチュートリアル進行（全7ステップ）を管理するコントローラ
/// </summary>
class TutorialController {
public:
    enum class Step {
        kShootTarget = 0, // 1. 射撃（全滅まで起き上がらない）
        kAmmoDrop,        // 2. 弾薬ドロップ（エリート特性・色変更・全滅）
        kSwitchWeapon,    // 3. 武器切り替え（マシンガンかどうかで復活有無変更・全滅）
        kReload,          // 4. リロード（ハンドガン2発・カバーリロード完了）
        kCover,           // 5. カバー（敵通常弾自動射撃・3回カバー・直撃時1メモリで回復・射撃停止）
        kSpecialAmmo,     // 6. 特殊弾（通常タイプ:ジャミング弾2回 -> 工兵タイプ:爆発弾2回）
        kTimer,           // 7. タイマー（5秒カウントダウン後に終了）
        kCompleted
    };

    static constexpr int kTotalSteps = 7;

    /// <summary>
    /// TitleScene の的1体分のチュートリアル操作用ビュー
    /// </summary>
    struct TargetView {
        AreneMikanEngine::Object3d* object = nullptr;
        AreneMikanEngine::Vector3 basePosition{};
        AreneMikanEngine::Vector3 aabbSize{ 1.0f, 1.5f, 0.3f };
        int* hp = nullptr;
        int* maxHp = nullptr;
        bool* preventAutoRise = nullptr;
        bool* isElite = nullptr;
        bool* isInvincible = nullptr;
        std::function<bool()> canBeShot;
        std::function<bool()> isDown;
        std::function<void()> forceFall;
        std::function<void()> forceRise;
        std::function<void(const AreneMikanEngine::Vector4&)> setColor;
    };

    /// <summary>
    /// TitleScene から渡される実行コンテキスト
    /// </summary>
    struct Context {
        std::vector<TargetView> targets;
        std::vector<std::unique_ptr<EnemyProjectile>>* projectiles = nullptr;
        ShootingPlayerController* playerController = nullptr;
        ShootingEffectManager* effectManager = nullptr;
        AreneMikanEngine::Camera* camera = nullptr;
        AreneMikanEngine::Vector3 playerBasePos{};
        float deltaTime = 1.0f / 60.0f;

        // 演出フィードバック用コールバック
        std::function<void(float intensity, float duration)> triggerCameraShake;
        std::function<void()> triggerDamageGrayscale;
        std::function<void(float strength)> triggerBlastRadialBlur;
        std::function<void(float duration)> triggerJammingNoise;
    };

    void Start(Context& ctx);
    void Update(Context& ctx);

    // ターゲットへの射撃命中時の通知（TitleScene のレイキャストから呼ぶ）
    void OnTargetHit(int targetIndex, Context& ctx);

    // 爆発弾への射撃命中判定（SpecialAmmo ステップ用）
    bool TryHitBlastProjectile(const AreneMikanEngine::Vector3& rayOrigin, const AreneMikanEngine::Vector3& rayDir, Context& ctx);

    Step GetCurrentStep() const { return stepState_ ? stepState_->GetStep() : Step::kShootTarget; }
    bool IsFinished() const { return isFinished_; }
    float GetProgressValue() const;
    float GetDisplayTimer() const;
    int GetCoverSuccessCount() const { return coverSuccessCount_; }
    int GetSpecialSubPhase() const { return static_cast<int>(specialSubPhase_); }
    const char* GetStepName() const;

#ifdef USE_IMGUI
    void ForceAdvanceStep(Context& ctx);
#endif

private:
    enum class SpecialSubPhase {
        kJamming = 0, // 通常兵タイプ + ジャミング弾2回
        kBlast = 1    // 工兵タイプ + 爆発弾2回
    };

    // State Pattern 基底インターフェース（チュートリアル進行ステップ）
    // 状態遷移:
    //   ShootTarget -> AmmoDrop -> SwitchWeapon -> Reload -> Cover -> SpecialAmmo -> Timer -> Completed
    class ITutorialStepState {
    public:
        virtual ~ITutorialStepState() = default;
        virtual Step GetStep() const = 0;
        virtual const char* GetStepName(const TutorialController& controller) const = 0;
        virtual void OnEnter(TutorialController& controller, Context& ctx) = 0;
        virtual void Update(TutorialController& controller, Context& ctx) = 0;
        virtual void OnTargetKilled(TutorialController& controller, TargetView& target, Context& ctx) {
            (void)controller; (void)target; (void)ctx;
        }
        virtual bool TryHitBlastProjectile(TutorialController& controller, const AreneMikanEngine::Vector3& rayOrigin,
                                           const AreneMikanEngine::Vector3& rayDir, Context& ctx) {
            (void)controller; (void)rayOrigin; (void)rayDir; (void)ctx;
            return false;
        }
        virtual void OnProjectileResolved(TutorialController& controller) {
            (void)controller;
        }
        virtual float GetDisplayTimer(const TutorialController& controller) const {
            (void)controller;
            return 0.0f;
        }
    };
    class ShootTargetStepState;
    class AmmoDropStepState;
    class SwitchWeaponStepState;
    class ReloadStepState;
    class CoverStepState;
    class SpecialAmmoStepState;
    class TimerStepState;
    class CompletedStepState;

    static std::unique_ptr<ITutorialStepState> CreateStepState(Step step);
    void ChangeStepState(std::unique_ptr<ITutorialStepState> nextState, Context& ctx);
    void EnterStep(Step nextStep, Context& ctx);
    void SetupTargets(Context& ctx, const AreneMikanEngine::Vector4& color, int maxHp, bool isElite, bool preventAutoRise, bool isInvincible, bool standUp);
    void SpawnEnemyProjectile(EnemyProjectile::Type type, Context& ctx);
    void UpdateStepProjectiles(Context& ctx, bool countCoverSuccess);
    void ApplyTutorialDamageAndRecoverIfNeeded(Context& ctx, int damage);
    static bool AreAllTargetsDown(const Context& ctx);

    std::unique_ptr<ITutorialStepState> stepState_;
    bool isFinished_ = false;

    // ステップごとの内部状態
    float shootTimer_ = 0.0f;
    int nextShootTargetIdx_ = 0;
    int coverSuccessCount_ = 0;
    float recoverDelayTimer_ = -1.0f;

    SpecialSubPhase specialSubPhase_ = SpecialSubPhase::kJamming;
    int specialShotsFired_ = 0;
    int specialShotsResolved_ = 0;

    float timerCountdown_ = 0.0f;
};
