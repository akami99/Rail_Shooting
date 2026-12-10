#pragma once
#include <MathTypes.h>
#include <cstdint>

namespace AreneMikanEngine {
namespace Swarm {

enum class DroneState : uint32_t {
    kCruise = 0,    // 巡航 (Boids群れ移動)
    kCharge = 1,    // 突撃 (プレイヤーへ直線突撃)
    kDead = 2,      // 死亡/非表示
    kCrashing = 3,  // 撃破後の墜落・残骸
    kReturning = 4  // 帰還 (カバーされて本隊アンカーへ帰還中)
};

// 突撃グループの編隊・螺旋回転パラメータ
struct ChargeFormationSettings {
    float orbitSpeed = 3.6f;          // 螺旋周回速度 (rad/s)
    float spiralTwist = 0.8f;         // 前後位置に応じた螺旋ねじれ (rad/m)

    // 3機編成 (リーダー中心 + 左右2機)
    float radius3 = 1.25f;            // 左右2機の中心からの距離 (1まわり外)

    // 10機編成 (リーダー中心 + 前方1機 + ずらし四方4機 + 四方4機)
    float frontOffset10 = 1.55f;      // 進行方向前方1機の前方距離
    float innerRadius10 = 1.25f;      // 前方と四方の間 4機の距離 (1まわり外)
    float innerFront10 = 0.80f;       // 同4機の前方オフセット
    float outerRadius10 = 2.35f;      // 四方4機の距離 (2まわり外)
    float outerFront10 = 0.0f;        // 同4機の前後オフセット

    // 最終攻撃時 (リーダー中心 + 四方4機 + 残り前方配置)
    float finalQuadRadius = 2.10f;    // 四方4機の距離
    float finalQuadFront = 0.0f;      // 四方4機の前後オフセット
    float finalFrontStart = 1.10f;    // 残り前方機体の開始前方オフセット
    float finalFrontStepZ = 0.42f;    // 残り前方機体の前後間隔
    float finalFrontRadius = 1.00f;   // 残り前方機体の螺旋半径
};

// GPU/CPU 共通構造体 (48 bytes, 16バイト境界アライメント)
struct DroneData {
    AreneMikanEngine::Vector3 position;        // 位置 (12 bytes)
    float hp;                                  // 耐久値 (4 bytes)
    AreneMikanEngine::Vector3 velocity;        // 速度ベクトル (12 bytes)
    uint32_t state;                            // AI状態 (4 bytes)
    AreneMikanEngine::Vector3 target;          // 個別目標地点 (12 bytes)
    float stateTimer;                          // 状態タイマー (4 bytes)
};

// 定数バッファ (256バイト境界アライメント)
struct SwarmGlobalConstants {
    AreneMikanEngine::Vector3 playerPosition;  // プレイヤー座標 (12 bytes)
    float deltaTime;                           // フレーム経過時間 (4 bytes)
    uint32_t droneCount;                       // 総ドローン数 (4 bytes)
    float maxSpeed;                            // 最大移動速度 (4 bytes)
    float neighborRadius;                      // Boids近傍探索半径 (4 bytes)
    float separationDist;                      // 分離距離 (4 bytes)
    AreneMikanEngine::Vector3 boundsMin;       // 移動可能境界最小 (12 bytes)
    float separationWeight;                    // 分離ウェイト (4 bytes)
    AreneMikanEngine::Vector3 boundsMax;       // 移動可能境界最大 (12 bytes)
    float alignmentWeight;                     // 整列ウェイト (4 bytes)
    float cohesionWeight;                      // 結合ウェイト (4 bytes)
    float targetWeight;                        // 目標誘導ウェイト (4 bytes)
    float attackDistance;                      // 突撃移行距離 (4 bytes)
    float chargeSpeed;                         // 突撃時速度 (4 bytes)
    AreneMikanEngine::Vector3 cameraPosition;  // カメラ座標 (12 bytes)
    float padding0;                            // パディング (4 bytes)

    // プレイヤー攻撃（銃撃レイ判定）
    AreneMikanEngine::Vector3 rayOrigin;     // 射撃レイ原点 (12 bytes)
    float rayRadius;                         // 判定半径 (4 bytes)
    AreneMikanEngine::Vector3 rayDirection;  // 射撃レイ方向 (12 bytes)
    float attackDamage;                      // ダメージ量 (4 bytes, 0なら攻撃なし)
};

// 外部設定ファイル(JSON)から読み込むシミュレーション既定値・プリセット
struct SwarmSimulationConfig {
    // 初期化時の既定値
    float maxSpeed = 16.0f;
    float neighborRadius = 12.0f;
    float separationDist = 3.5f;
    AreneMikanEngine::Vector3 boundsMin = { -60.0f, -5.0f, 10.0f };
    AreneMikanEngine::Vector3 boundsMax = { 60.0f, 40.0f, 160.0f };
    float separationWeight = 2.2f;
    float alignmentWeight = 1.0f;
    float cohesionWeight = 1.1f;
    float targetWeight = 0.9f;
    float attackDistance = 30.0f;
    float chargeSpeed = 18.0f;
    float rayRadius = 2.0f;

    // ボス戦モード用プリセット
    float bossDroneScale = 0.32f;
    float bossMaxSpeed = 14.0f;
    float bossChargeSpeed = 16.0f;
    float bossNeighborRadius = 5.5f;
    float bossSeparationDist = 1.5f;
    float bossScatterMaxSpeed = 28.0f;

    // 通常スポーンモード用プリセット
    float spawnNeighborRadius = 8.0f;
    float spawnSeparationDist = 2.5f;
    float spawnMaxSpeed = 15.0f;
    float spawnChargeSpeed = 22.0f;
};

} // namespace Swarm
} // namespace AreneMikanEngine
