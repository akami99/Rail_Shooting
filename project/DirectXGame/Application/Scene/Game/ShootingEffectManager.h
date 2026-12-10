#pragma once
#include "MathTypes.h"
#include <cstdint>
#include <string>

/// <summary>
/// シューティングシーンのパーティクルエフェクトの初期化・発生・完了判定を管理するクラス
/// </summary>
class ShootingEffectManager {
public:
    ShootingEffectManager() = default;
    ~ShootingEffectManager() = default;

    // 初期化（全パーティクルグループ・エミッター生成）
    void Initialize();

    // 各種エフェクト発生
    void EmitPlayerHit(const AreneMikanEngine::Vector3& hitPos);
    void EmitBossCharge(const AreneMikanEngine::Vector3& pos);
    void EmitBossAttack(const AreneMikanEngine::Vector3& pos);
    void EmitReloadComplete(const AreneMikanEngine::Vector3& pos);
    void EmitAmmoSpark(const AreneMikanEngine::Vector3& pos, uint32_t count);
    void EmitSpark(const AreneMikanEngine::Vector3& pos, uint32_t count = 24);
    void EmitCylinder(const AreneMikanEngine::Vector3& pos, uint32_t count = 8);

    // クリア待機対象エフェクトの再生状態確認・停止
    bool AreClearEffectsFinished() const;
    void StopClearWaitEffects();

    // 全パーティクルクリア
    void ClearAll();

private:
    void InitializeSceneEffects();
};
