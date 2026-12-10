#pragma once

#include "SwarmTypes.h"
#include "Model/Model.h"
#include "Camera/Camera.h"
#include "Sprite/HpGaugeWidget.h"
#include "Sprite/Sprite.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <memory>
#include <vector>
#include <string>

namespace AreneMikanEngine {

class SwarmManager {
public:
    // カメラ変換用定数バッファ
    struct CameraTransformBuffer {
        AreneMikanEngine::Matrix4x4 viewProjection;
        AreneMikanEngine::Vector3 cameraPosition;
        float droneScale = 1.5f;
        float crashDissolveThreshold = 0.0f;
        float dissolveEdgeRange = 0.08f;
        AreneMikanEngine::Vector2 padding0 = { 0.0f, 0.0f };
        AreneMikanEngine::Vector3 dissolveEdgeColor = { 0.0f, 1.0f, 0.8f };
        float padding1 = 0.0f;
    };

    struct AttackCommand {
        AreneMikanEngine::Vector3 rayOrigin = { 0.0f, 0.0f, 0.0f };
        AreneMikanEngine::Vector3 rayDirection = { 0.0f, 0.0f, 1.0f };
        float rayRadius = 2.0f;
        float damage = 0.0f;
    };

    // 突撃グループ構造体（第二形態・最終形態用）
    struct ChargeGroup {
        std::vector<uint32_t> droneIndices;
        std::vector<AreneMikanEngine::Vector3> localOffsets;
        std::vector<bool> orbitableFlags;
        uint32_t leaderIndex = 0; // グループリーダー（爆発実行機）
        AreneMikanEngine::Vector3 centerPos = { 0.0f, 0.0f, 0.0f };
        AreneMikanEngine::Vector3 velocity = { 0.0f, 0.0f, 0.0f };
        float orbitTimer = 0.0f;
        float speed = 6.0f;
        float hitRadius = 2.2f;
        int hp = 1;
        int maxHp = 1;
        bool isFinalGroup = false;
        bool isDead = false;
        HpGaugeWidget hpGauge;
    };

    // フレームごとのイベント通知（エフェクト・スコア・被弾・クリア判定用）
    struct FrameEvents {
        std::vector<AreneMikanEngine::Vector3> hitPositions;
        std::vector<AreneMikanEngine::Vector3> destroyedPositions;
        std::vector<AreneMikanEngine::Vector3> selfDestructPositions;
        std::vector<AreneMikanEngine::Vector3> chargeStartPositions;
        int dronesKilledByPlayer = 0;
        int playerDirectHits = 0;     // 直撃ヒット数（通常時：10ダメージ）
        int playerGroupBlastHits = 0; // グループ自爆ヒット数（カバー時：3ダメージ）
        bool bossDefeated = false;
    };

public:
    SwarmManager() = default;
    ~SwarmManager() = default;

    // 初期化
    void Initialize(uint32_t droneCount = 512,
                    const std::string& modelDirectory = "Resources/Assets/Models/ShootingScene/enemy",
                    const std::string& modelFilename = "enemy.obj");

    // シミュレーション更新
    void Update(float deltaTime, const AreneMikanEngine::Vector3 & playerPos, AreneMikanEngine::Camera* camera, const AttackCommand* attackCmd = nullptr, bool isPlayerCovering = false);

    // 描画 (GPU Instancing)
    void Draw(AreneMikanEngine::Camera* camera);

    // 突撃グループの頭上HPゲージ更新・描画
    void UpdateHpGauges(AreneMikanEngine::Camera* camera, float clientWidth, float clientHeight);
    void DrawHpGauges();

    // ドローンのスポーン（指定位置を中心に半径radius以内にcount機を配置：主にイントロ演出用）
    void SpawnDrones(uint32_t count, const AreneMikanEngine::Vector3 & centerPos, float radius = 20.0f);

    // ボス戦の開始（正面少し上に集め、3区間移動・攻撃ロジックを有効化）
    void StartBossBattle(uint32_t count, const AreneMikanEngine::Vector3& playerBasePos, float baseYaw, bool keepExistingPositions = false);

    // ボス登場侵入演出の開始と更新
    void StartBossEntrance(uint32_t count, const AreneMikanEngine::Vector3& playerBasePos, float baseYaw, const AreneMikanEngine::Vector3& spawnPos);
    void UpdateBossEntrance(float deltaTime, const AreneMikanEngine::Vector3& anchorPos, AreneMikanEngine::Camera* camera);

    // 指定機数の突撃を発動
    void TriggerCharge(uint32_t count, const AreneMikanEngine::Vector3& playerPos);

    // ドローンをクリア
    void ClearDrones() {
        isActive_ = false;
        pendingSpawn_ = false;
        isBossMode_ = false;
        crashDissolveThreshold_ = 0.0f;
        chargeGroups_.clear();
        std::fill(crashSleeping_.begin(), crashSleeping_.end(), false);
    }

    // スウォームがアクティブ（スポーン済み）か
    bool IsActive() const { return isActive_; }
    bool IsBossMode() const { return isBossMode_; }
    bool IsBossDefeated() const { return isBossDefeated_; }

    // ボス戦カメラ区間 (-1: 左, 0: 正面, +1: 右) と目標カメラ角度
    int GetCurrentCameraSection() const { return currentSection_; }
    float GetTargetCameraYaw() const;
    float GetTargetCameraPitch() const;

    // 照準レイがドローンまたは突撃グループに当たっているか
    bool IsRayHitting(const AreneMikanEngine::Vector3& rayOrigin, const AreneMikanEngine::Vector3& rayDir) const;

    // 自動照準用のターゲット座標を取得 (優先順位: 突撃グループ -> 個別突撃機 -> 巡航機)
    bool GetAutoAimTarget(AreneMikanEngine::Vector3& outTargetPos) const;

    // 墜落ドローン一斉ディゾルブ閾値設定 (0.0: 通常, 0.0〜1.0: 消滅進行)
    void SetCrashDissolveThreshold(float threshold) { crashDissolveThreshold_ = threshold; }

    // 墜落残骸ドローンの中心座標を取得
    bool GetCrashCenter(AreneMikanEngine::Vector3& outCenter) const;

    // 直近フレームのイベント取得
    const FrameEvents& GetFrameEvents() const { return frameEvents_; }

    // ボス形態 (1: 第一形態, 2: 第二形態, 3: 最終形態)
    int GetBossPhase() const;
    uint32_t GetMaxBossHp() const { return bossMaxHp_; }
    float GetNoShootTimer() const { return noShootTimer_; }
    float GetPeriodicAttackTimer() const { return periodicAttackTimer_; }
    float GetEvadeCooldownTimer() const { return evadeCooldownTimer_; }

    // リスポーン設定 (最大リスポーン数制限)
    void SetMaxRespawnCount(uint32_t count) { maxRespawnCount_ = count; }
    uint32_t GetMaxRespawnCount() const { return maxRespawnCount_; }
    uint32_t GetTotalRespawnedCount() const { return totalRespawnedCount_; }

    // 突撃以降距離の設定(0.0f にすると突撃しない)
    void SetAttackDistance(float dist) { settings_.attackDistance = dist; }
    void SetMaxSpeed(float maxSpeed) { settings_.maxSpeed = maxSpeed; }

    // パラメータ取得・設定
    bool LoadConfig(const std::string& configPath = "Resources/Configs/swarm_config.json");
    bool SaveConfig(const std::string& configPath = "Resources/Configs/swarm_config.json") const;
    void ApplyDefaultConfigToSettings();
    const Swarm::SwarmGlobalConstants& GetSettings() const { return settings_; }
    void SetSettings(const Swarm::SwarmGlobalConstants& settings) { settings_ = settings; }
    uint32_t GetDroneCount() const { return droneCount_; }
    float GetDroneScale() const { return droneScale_; }
    void SetDroneScale(float scale) { droneScale_ = scale; }
    float GetCrashCollisionRadiusScale() const { return crashCollisionRadiusScale_; }
    void SetCrashCollisionRadiusScale(float scale) { crashCollisionRadiusScale_ = scale; }
    float GetCrashGroundFriction() const { return crashGroundFriction_; }
    void SetCrashGroundFriction(float friction) { crashGroundFriction_ = friction; }
    float GetCrashBounciness() const { return crashBounciness_; }
    void SetCrashBounciness(float bounciness) { crashBounciness_ = bounciness; }
    float GetCrashPushStrength() const { return crashPushStrength_; }
    void SetCrashPushStrength(float strength) { crashPushStrength_ = strength; }
    // 突撃グループ編隊・螺旋設定の取得/設定とスロット座標計算（実戦・エディタ共有）
    const Swarm::ChargeFormationSettings& GetChargeFormationSettings() const { return formationSettings_; }
    void SetChargeFormationSettings(const Swarm::ChargeFormationSettings& settings) { formationSettings_ = settings; }
    void ComputeChargeFormationSlots(size_t count, bool isFinalGroup,
                                     std::vector<AreneMikanEngine::Vector3>& outLocalSlots,
                                     std::vector<bool>& outOrbitable) const;
    static AreneMikanEngine::Vector3 EvaluateFormationOffset(const AreneMikanEngine::Vector3& localSlot, bool orbitable,
                                           float orbitTimer, float orbitSpeed, float spiralTwist,
                                           const AreneMikanEngine::Vector3& right, const AreneMikanEngine::Vector3& up, const AreneMikanEngine::Vector3& forward);

    const std::vector<Swarm::DroneData>& GetDronesData() const { return dronesShadow_; }
    uint32_t GetAliveDroneCount() const;

private:
    void InitializeBuffers();
    void InitializePipeline();
    void InitializeModel(const std::string& directory, const std::string& filename);
    void CreateChargeGroup(const std::vector<uint32_t>& indices, bool isFinalGroup, const AreneMikanEngine::Vector3& playerPos);
    void UpdateBossSimulation(float deltaTime, const AreneMikanEngine::Vector3& playerPos, const AttackCommand* attackCmd, bool isPlayerCovering);
    void UpdateIntroSimulation(float deltaTime, const AreneMikanEngine::Vector3& targetCenter);
    void UpdateCrashingDrones(float deltaTime);

    // ボス戦フェーズの State Pattern 基底インターフェース（内部実装詳細としてカプセル化）
    // 状態遷移:
    //   BossPhase1State (個別突撃) --[生存 <= 50%]--> BossPhase2State (グループ突撃)
    //                                --[生存 <= 15機]--> BossPhaseFinalState (最終突撃)
    class ISwarmBossPhaseState {
    public:
        virtual ~ISwarmBossPhaseState() = default;
        virtual int GetPhaseNumber() const = 0;
        virtual void OnEnter(SwarmManager& manager, const AreneMikanEngine::Vector3& playerPos) {
            (void)manager;
            (void)playerPos;
        }
        virtual void CheckTransition(SwarmManager& manager, const AreneMikanEngine::Vector3& playerPos) = 0;
        virtual void Update(SwarmManager& manager, float deltaTime, const AreneMikanEngine::Vector3& playerPos) = 0;
        virtual bool CanTriggerNormalCharge() const { return true; }
        virtual void ExecuteCharge(SwarmManager& manager, const std::vector<uint32_t>& selectedIndices, const AreneMikanEngine::Vector3& playerPos) const = 0;
        virtual bool ShouldUpdateCameraSection() const { return true; }
        virtual float ComputeAnchorLateral(float bossMoveTimer) const { return std::sin(bossMoveTimer * 0.55f) * 14.5f; }
        virtual float GetTargetCameraYaw(const SwarmManager& manager) const;
        virtual float GetTargetCameraPitch(const SwarmManager& manager) const;
    };
    class BossPhase1State;
    class BossPhase2State;
    class BossPhaseFinalState;

    void ChangeBossPhaseState(std::unique_ptr<ISwarmBossPhaseState> nextState, const AreneMikanEngine::Vector3& playerPos = { 0.0f, 0.0f, 0.0f });
    void TriggerFinalChargeGroup(const AreneMikanEngine::Vector3& playerPos);

private:
    template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

    // ドローン総数
    uint32_t droneCount_ = 512;

    // Ping-Pong StructuredBuffer (Buffer 0 & Buffer 1)
    ComPtr<ID3D12Resource> droneBuffers_[2];
    ComPtr<ID3D12Resource> intermediateUploadBuffer_;
    uint32_t srvIndices_[2] = { 0, 0 };
    uint32_t uavIndices_[2] = { 0, 0 };
    uint32_t readIndex_ = 0;
    uint32_t writeIndex_ = 1;

    // 定数バッファ
    ComPtr<ID3D12Resource> constantBuffer_;
    Swarm::SwarmGlobalConstants* mappedConstants_ = nullptr;

    ComPtr<ID3D12Resource> cameraConstantBuffer_;
    CameraTransformBuffer* mappedCameraConstants_ = nullptr;

    // パイプライン (Compute)
    ComPtr<ID3D12RootSignature> computeRootSignature_;
    ComPtr<ID3D12PipelineState> computePSO_;

    // パイプライン (Draw)
    ComPtr<ID3D12RootSignature> drawRootSignature_;
    ComPtr<ID3D12PipelineState> drawPSO_;

    // 描画モデル
    std::unique_ptr<AreneMikanEngine::Model> droneModel_;
    uint32_t textureSrvIndex_ = 0;
    uint32_t dissolveMaskSrvIndex_ = 0;
    float crashDissolveThreshold_ = 0.0f;
    float bossGroundY_ = 0.0f;
    float crashCollisionRadiusScale_ = 0.5f;
    float crashGroundFriction_ = 0.82f;
    float crashBounciness_ = 0.25f;
    float crashPushStrength_ = 0.4f;

    // シミュレーション設定値
    Swarm::SwarmSimulationConfig config_{};
    Swarm::SwarmGlobalConstants settings_{};
    Swarm::ChargeFormationSettings formationSettings_{};

    // リスポーン制限
    uint32_t maxRespawnCount_ = 200;
    uint32_t totalRespawnedCount_ = 0;
    float respawnTimer_ = 0.0f;

    // スポーン状態
    bool isActive_ = false;
    bool pendingSpawn_ = false;
    bool needGpuSync_ = false;
    std::vector<Swarm::DroneData> pendingSpawnData_;
    std::vector<Swarm::DroneData> dronesShadow_;
    std::vector<bool> crashSleeping_;
    float droneScale_ = 0.2f;

    // ボス戦専用パラメータ
    bool isBossMode_ = false;
    bool isBossDefeated_ = false;
    std::unique_ptr<ISwarmBossPhaseState> bossPhaseState_;
    uint32_t bossMaxHp_ = 100;
    AreneMikanEngine::Vector3 bossPlayerBasePos_ = { 0.0f, 0.0f, 0.0f };
    float bossBaseYaw_ = 0.0f;
    float bossMoveTimer_ = 0.0f;
    float noShootTimer_ = 0.0f;
    float periodicAttackTimer_ = 0.0f;
    float evadeCooldownTimer_ = 0.0f;
    int currentSection_ = 0; // -1: 左, 0: 正面, +1: 右

    std::vector<ChargeGroup> chargeGroups_;
    FrameEvents frameEvents_{};
};

} // namespace AreneMikanEngine
