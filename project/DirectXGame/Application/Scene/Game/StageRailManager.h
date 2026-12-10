#pragma once
#include "LevelLoader.h"
#include "MathTypes.h"
#include "Object3d.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace AreneMikanEngine { class Camera; }

/// <summary>
/// ステージのレール移動軌道計算および地形オブジェクト（フロア・エスカレーター・高台）を管理するクラス
/// </summary>
class StageRailManager {
public:
    StageRailManager() = default;
    ~StageRailManager() = default;

    // レールデータの初期化
    void InitializeRail(const AreneMikanEngine::LevelData* levelData);

    // 地形設定の外部ファイル読込・保存
    bool LoadEnvironmentConfig(const std::string& configPath = "Resources/Configs/stage_environment.json");
    bool SaveEnvironmentConfig(const std::string& configPath = "Resources/Configs/stage_environment.json") const;

    // 地形オブジェクトの初期化
    void InitializeTerrain(AreneMikanEngine::Camera* camera, const AreneMikanEngine::Vector3& transitionEdgeColor);

    // 地形オブジェクトの更新・ディゾルブ解除・描画・解放
    void UpdateTerrain(uint32_t viewIndex, AreneMikanEngine::Camera* camera);
    void ClearTerrainDissolve(const AreneMikanEngine::Vector3& transitionEdgeColor);
    void DrawTerrain();
    void ForEachTerrainObject(const std::function<void(AreneMikanEngine::Object3d*)>& func);
    void Finalize();

#ifdef USE_IMGUI
    void UpdateImGui();
#endif

    // レール座標計算
    AreneMikanEngine::Vector3 CalculateRailPosition(float progress) const;
    AreneMikanEngine::Vector3 GetCameraRailPosition(float progress, float playerEyeHeight) const;

    // 進行状態アクセッサ
    float GetProgress() const { return cameraProgress_; }
    void SetProgress(float progress) { cameraProgress_ = progress; }
    void AdvanceProgress(float delta) { cameraProgress_ += delta; }
    float GetMaxProgress() const { return maxProgress_; }
    float GetCameraSpeed() const { return kCameraSpeed; }

    bool IsMovementPaused() const { return isMovementPaused_; }
    void SetMovementPaused(bool paused) { isMovementPaused_ = paused; }

private:
    struct FloorSettings {
        AreneMikanEngine::Vector3 position;
        AreneMikanEngine::Vector3 rotation;
        AreneMikanEngine::Vector3 scale;
        AreneMikanEngine::Vector2 uvScale;
    };
    struct EscalatorSettings {
        AreneMikanEngine::Vector3 position;
        AreneMikanEngine::Vector3 rotation;
        AreneMikanEngine::Vector3 scale;
    };
    struct HillSettings {
        AreneMikanEngine::Vector3 position;
        AreneMikanEngine::Vector3 rotation;
        AreneMikanEngine::Vector3 scale;
    };

    // レールデータ
    std::vector<AreneMikanEngine::LevelData::BezierControlPoint> railPoints_;
    float cameraProgress_ = 0.0f;
    float maxProgress_ = 190.0f;
    bool isMovementPaused_ = false;
    static constexpr float kCameraSpeed = 0.35f;

    // 地形オブジェクト
    std::unique_ptr<AreneMikanEngine::Object3d> floorObject_;
    std::unique_ptr<AreneMikanEngine::Object3d> escalatorObject_;
    std::unique_ptr<AreneMikanEngine::Object3d> hillObject_;

    FloorSettings floorSettings_ = { {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {60.0f, 80.0f} };
    EscalatorSettings escalatorSettings_ = { {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f} };
    HillSettings hillSettings_ = { {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f} };

    static inline const std::string kFloorModelDirectory = "Resources/Assets/Models/ShootingScene/floor";
    static inline const std::string kFloorModel = "floor.obj";
    static inline const std::string kEscalatorModelDirectory = "Resources/Assets/Models/ShootingScene/escalator";
    static inline const std::string kEscalatorModel = "escalator.obj";
    static inline const std::string kHillModelDirectory = "Resources/Assets/Models/ShootingScene/hill";
    static inline const std::string kHillModel = "hill.obj";
    static inline const std::string kTilePath = "tile.png";
};
