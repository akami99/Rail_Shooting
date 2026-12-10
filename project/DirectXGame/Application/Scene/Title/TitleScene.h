#pragma once
#include "BaseScene.h"
#include "MathTypes.h"
#include <memory>
#include <vector>
#include <numbers>

#include "Camera.h"
#include "DebugCamera.h"
#include "Object3d.h"
#include "HpGaugeWidget.h"
#include "Sprite.h"
#include "LightTypes.h"
#include "Game/EnemyProjectile.h"
#include "Game/ShootingEffectManager.h"
#include "Game/ShootingHUD.h"
#include "Game/ShootingPlayerController.h"
#include "TutorialController.h"

class TitleScene : public AreneMikanEngine::BaseScene {
public:
  void Initialize() override;
  void Update() override;
  void Draw() override;
  void Finalize() override;

private:
  // 照準更新
  void UpdateCrosshairAndRaycast();
  // カバー更新
  void UpdateCover();
  // プレイヤーの射撃処理
  void UpdatePlayerShot();
  // 的の倒れ・起き上がり・タイマー更新
  void UpdateTargetsAnimation();
  // 看板の倒れ更新＆シーン遷移
  void UpdateStartBoardAnimation(bool triggerSceneTransition = true);
  // チュートリアル看板の倒れ更新
  void UpdateTutorialBoardAnimation();
  // チュートリアル用コンテキスト構築
  TutorialController::Context BuildTutorialContext();
  // チュートリアル中のターゲットHPゲージ更新・描画
  void UpdateTutorialTargetHpGauges();
  void DrawTutorialTargetHpGauges();
  // チュートリアル中の環境（看板・床・壁・カバー）への着弾エフェクト
  void EmitTutorialEnvironmentHit(const AreneMikanEngine::Vector3& rayOrigin, const AreneMikanEngine::Vector3& rayDir);
  // チュートリアル中のポストエフェクト＆カメラシェイク更新
  void UpdateTutorialEffects();
  // スポットライト更新（スタート看板が起きている間のみ点灯）
  void UpdateSpotLight();
  // 敵の交互射撃ルーチン
  void UpdateEnemyShooting();
  // 弾の移動・自動カバー判定・消滅処理
  void UpdateProjectiles();

  // 入場演出（まばたき明転）の更新処理
  void UpdateIntroBlink();

  // 退場演出の開始処理
  void StartTransitionOut();
  // 退場演出の更新処理
  void UpdateTransitionOut();

  // ゲームカメラの更新
  void UpdateGameCamera();

#ifdef USE_IMGUI
  // ImGui操作の更新
  void UpdateImGui();
#endif

  // 直方体とレイの交差判定
  bool IntersectRayAABB(const AreneMikanEngine::Vector3& rayOrigin, const AreneMikanEngine::Vector3& rayDir, const AreneMikanEngine::AABB& aabb, float& outT);

  bool IsTargetHiddenByCover(int targetIdx);

  // 中心座標とサイズから AABB を生成するヘルパー
  AreneMikanEngine::AABB MakeAABB(const AreneMikanEngine::Vector3 &center, const AreneMikanEngine::Vector3 &size);

  // 退場演出用の進行度算出描画ヘルパー
  void DrawObjectWithTransition(AreneMikanEngine::Object3d *obj, float startTime, float duration);

private:
  // --- シーンの進行フェーズ (State Pattern) ---
  class ITitlePhaseState {
  public:
    virtual ~ITitlePhaseState() = default;
    virtual void OnEnter(TitleScene& scene) { (void)scene; }
    virtual void Update(TitleScene& scene) = 0;
    virtual bool IsTransitionOut() const { return false; }
  };
  class IntroBlinkPhaseState;
  class MainPhaseState;
  class EnteringTutorialPhaseState;
  class TutorialPhaseState;
  class ExitingTutorialPhaseState;
  class TransitionOutPhaseState;

  void ChangePhaseState(std::unique_ptr<ITitlePhaseState> nextState);
  std::unique_ptr<ITitlePhaseState> phaseState_;

  float introTimer_ = 0.0f;                   // 入場演出の経過時間(s)
  static constexpr float kIntroBlinkDuration = 1.0f; // 入場まばたきの長さ(s)
  float transitionTimer_ = 0.0f;              // 退場演出の経過時間(s)
  static constexpr float kTransitionOutDuration = 2.5f; // 退場演出全体の長さ(s)

  // カメラ(必ずスマートポインタにすること)
  std::unique_ptr<AreneMikanEngine::Camera> camera_;
  struct CameraSettings {
    AreneMikanEngine::Vector3 translate;
    AreneMikanEngine::Vector3 rotate;
    float fovY;
  };
  CameraSettings cameraSettings_{{0.0f, 1.5f, -1.5f}, {0.0f, 0.0f, 0.0f}, 45.0f};

  struct DirectionalLightSettings {
    AreneMikanEngine::Vector4 color = {1.0f, 1.0f, 1.0f, 1.0f};
    AreneMikanEngine::Vector3 direction = {0.0f, -1.0f, 0.3f};
    float intensity = 1.0f;
  };
  DirectionalLightSettings directionalLightSettings_;
  AreneMikanEngine::DirectionalLight savedDirectionalLight_{};

  struct SpotLightSettings {
    AreneMikanEngine::Vector4 color = {1.0f, 1.0f, 0.0f, 1.0f};
    AreneMikanEngine::Vector3 position = {0.0f, 0.1f, 20.5f};
    AreneMikanEngine::Vector3 direction = {0.0f, 0.6f, 0.8f};
    float intensity = 4.0f;
    float distance = 10.0f;
    float decay = 10.0f;
    float angleDeg = 45.0f;
    float falloffStartDeg = 30.0f;
  };
  SpotLightSettings spotLightSettings_;
  AreneMikanEngine::PointLight savedPointLight_{};
  AreneMikanEngine::SpotLight savedSpotLight_{};

  AreneMikanEngine::DebugCamera debugCamera_;
  bool useDebugCamera_ = false;

  // --- スタート看板の状態 ---
  enum class StartBoardState {
      kStanding,
      kFalling,
      kDown
  };

  // ゲームオブジェクト(必ずスマートポインタにすること)
  // 3Dオブジェクト
  std::unique_ptr<AreneMikanEngine::Object3d> floorObject_;
  std::unique_ptr<AreneMikanEngine::Object3d> backWallObject_;
  std::unique_ptr<AreneMikanEngine::Object3d> backdropWallObject_; // 背景遮蔽用壁（ディゾルブ時のクリア色露出防止）
  std::unique_ptr<AreneMikanEngine::Object3d> playerCoverObject_;
  std::unique_ptr<AreneMikanEngine::Object3d> startBoardObject_;
  std::unique_ptr<AreneMikanEngine::Object3d> tutorialBoardObject_;
  // スプライト
  std::unique_ptr<AreneMikanEngine::Sprite> titleTextSprite_;
  std::unique_ptr<AreneMikanEngine::Sprite> controlSprite_;
  std::unique_ptr<AreneMikanEngine::Sprite> crosshairSprite_;

  // オブジェクト設定
  struct FloorObjectSettings {
      AreneMikanEngine::Vector3 position_;
      AreneMikanEngine::Vector3 scale_;
      AreneMikanEngine::Vector2 uvScale_;
  };
  FloorObjectSettings floorObjectSettings_ = {
      {0.0f, 0.0f, -15.0f}, {4.0f, 1.0f, 3.0f}, { 10.0f, 10.0f } };

  struct BackWallObjectSettings {
      AreneMikanEngine::Vector3 position_;
      AreneMikanEngine::Vector3 scale_;
      AreneMikanEngine::Vector2 uvScale_;
  };
  BackWallObjectSettings backWallObjectSettings_ = {
      {0.0f, 9.0f, 30.0f}, {4.0f, 3.0f, 1.0f}, { 10.0f, 4.0f } };

  struct BackdropWallSettings {
      AreneMikanEngine::Vector3 position_ = { 0.0f, 9.0f, 33.0f }; // 通常壁(30.0f)の背後に配置
      AreneMikanEngine::Vector3 scale_ = { 30.0f, 25.0f, 1.0f };    // 画面全体を覆う拡大スケール
      AreneMikanEngine::Vector4 color_ = { 0.0f, 0.0f, 0.0f, 1.0f }; // デフォルト黒（白への切り替えも可）
  };
  BackdropWallSettings backdropWallSettings_;

  struct PlayerCoverObjectSettings {
      AreneMikanEngine::Vector3 position_;
      AreneMikanEngine::Vector2 uvScale_;
  };
  PlayerCoverObjectSettings playerCoverObjectSettings_ = {
      {0.0f, 0.5f, 0.5f}, {1.0f, 8.0f}};

  struct TargetCoverInfo {
      std::unique_ptr<AreneMikanEngine::Object3d> object_;
      AreneMikanEngine::Vector3 position_ = { 0.0f, 0.0f, 0.0f };
      AreneMikanEngine::Vector3 rotation_ = { 0.0f, 0.0f, 0.0f };
      AreneMikanEngine::Vector3 aabbSize_ = { 1.8f, 1.0f, 0.5f };
      AreneMikanEngine::Vector2 uvScale_ = { 1.0f, 8.0f };
  };
  std::vector<TargetCoverInfo> targetCovers_;

  // 4つのカバー設定(左から順に: 縦 → 横 → 縦(左半分隠し) → 横)
  struct CoverConfig {
      AreneMikanEngine::Vector3 pos;
      bool isVertical;
  };
  CoverConfig coverConfigs_[4] = {
      { {-7.5f, 0.9f, 24.5f}, true  }, // 1. 左外（縦長・動き始め）
      { {-4.0f, 0.3f, 24.5f}, false }, // 2. 左内（横長・最初のカバー）
      { { 4.5f, 0.9f, 24.5f}, true  }, // 3. 右内（縦長・敵の半分を隠すように配置）
      { { 7.5f, 0.3f, 24.5f}, false }  // 4. 右外（横長・動き始め）
  };
  static constexpr AreneMikanEngine::Vector3 kCoverVerticalSize = { 1.0f, 1.8f, 0.5f }; // 縦長カバーのサイズ
  static constexpr AreneMikanEngine::Vector3 kCoverVerticalRotate = { 0.0f, 0.0f, std::numbers::pi_v<float> *0.5f }; // 縦長カバーの回転角度

  struct StartBoardObjectInfo {
    AreneMikanEngine::Vector3 position_;
    AreneMikanEngine::Vector3 rotation_;
    AreneMikanEngine::Vector3 aabbSize_;
    StartBoardState state_ = StartBoardState::kStanding;
    float fallAngle_ = 0.0f; // 倒れた角度
  };
  StartBoardObjectInfo startBoardObjectSettings_ = {
      {0.0f, 0.0f, 22.0f}, {0.0f, 0.0f, 0.0f}, {3.0f, 1.5f, 0.3f}};

  struct TutorialBoardObjectInfo {
    AreneMikanEngine::Vector3 position_ = {-0.85f, 1.00f, 0.7f};
    AreneMikanEngine::Vector3 rotation_ = {0.0f, -0.5f, 0.0f};
    AreneMikanEngine::Vector3 scale_ = {0.16f, 0.16f, 0.05f};
    AreneMikanEngine::Vector3 baseAabbSize_ = {3.0f, 1.5f, 0.3f};
    StartBoardState state_ = StartBoardState::kStanding;
    float fallAngle_ = 0.0f;
  };
  TutorialBoardObjectInfo tutorialBoardSettings_;

  struct TargetBoardInfo;
  // 的の状態の State Pattern 基底インターフェース
  class ITargetState {
  public:
    virtual ~ITargetState() = default;
    virtual void OnEnter(TargetBoardInfo& target) { (void)target; }
    virtual void Update(TargetBoardInfo& target, float deltaTime) = 0;
    virtual bool CanBeShot() const { return false; }
    virtual void OnShot(TargetBoardInfo& target) { (void)target; }
  };
  class StandingTargetState;
  class FallingTargetState;
  class DownTargetState;
  class RisingTargetState;

  struct TargetBoardInfo {
    std::unique_ptr<AreneMikanEngine::Object3d> object_;
    AreneMikanEngine::Vector3 basePosition_ = {0.0f, 0.0f, 0.0f};
    AreneMikanEngine::Vector3 rotation_ = {0.0f, 0.0f, 0.0f};
    AreneMikanEngine::Vector3 aabbSize_ = {1.0f, 1.5f, 0.3f};
    std::unique_ptr<ITargetState> state_;
    float fallAngle_ = 0.0f; // 倒れた角度
    float downTimer_ = 0.0f; // 倒れてからの経過時間(カウント用)
    bool isMoving_ = false;      // 移動するか
    float moveSpeed_ = 0.0f;     // 移動速度（角周波数）
    float moveAmplitude_ = 1.0f; // 振幅（±1.0m で計2m移動）
    float moveTimer_ = 0.0f;     // 移動用タイマー
    int hp_ = 1;
    int maxHp_ = 1;
    bool preventAutoRise_ = false;
    bool isElite_ = false;
    bool isInvincible_ = false;
    AreneMikanEngine::Vector4 color_ = {1.0f, 1.0f, 1.0f, 1.0f};
    AreneMikanEngine::HpGaugeWidget hpGauge_;

    void ChangeState(std::unique_ptr<ITargetState> nextState) {
      state_ = std::move(nextState);
      if (state_) {
        state_->OnEnter(*this);
      }
    }
  };
  std::vector<TargetBoardInfo> targetBoards_;

  // 4体の初期配置(左外、左内、右内、右外)
  struct SpawnConfig {
      AreneMikanEngine::Vector3 pos;
      bool isMoving;
      float speed;
  };
  SpawnConfig configs_[4] = {
      { {-7.5f, 0.0f, 26.0f}, true,  1.5f }, // 0: 左外 (移動・少しゆっくり)
      { {-4.0f, 0.0f, 26.0f}, false, 0.0f }, // 1: 左内 (固定・カバー裏)
      { { 4.0f, 0.0f, 26.0f}, false, 0.0f }, // 2: 右内 (固定・カバー裏)
      { { 7.5f, 0.0f, 26.0f}, true,  2.3f }  // 3: 右外 (移動・速め)
  };

  // スプライト設定
  struct TitleTextSpriteSettings {
    AreneMikanEngine::Vector2 translate_;
    AreneMikanEngine::Vector2 scale_;
  };
  TitleTextSpriteSettings titleTextSpriteSettings_ = {
      {640.0f, 180.0f}, {320.0f, 256.0f} };

  struct ControlSpriteSettings {
    AreneMikanEngine::Vector2 translate_;
    AreneMikanEngine::Vector2 scale_;
  };
  ControlSpriteSettings controlSpriteSettings_ = {
      {1120.0f, 620.0f}, {256.0f, 128.0f} };

  struct CrosshairSpriteSettings {
    AreneMikanEngine::Vector4 colorAim_;   // 攻撃可能時の色
    AreneMikanEngine::Vector4 colorNoAim_; // 攻撃不可能時の色
  };
  CrosshairSpriteSettings crosshairSpriteSettings_ = {
      {1.0f, 0.0f, 0.0f, 1.0f},  // 攻撃可能時は赤
      {0.0f, 1.0f, 0.0f, 0.4f}}; // 攻撃不可能時は緑

  // 設定など
  int currentBlendMode_ = 1; // NormalBlend

  // --- カバー管理 ---
  bool isCovering_ = false;         // カバー中かどうか
  float coverYOffset_ = 0.0f;       // カバー時のY座標オフセット
  static constexpr float kCoverYTarget = -0.5f; // カバー時のY座標目標値

  // --- 照準中のターゲット情報 ---
  enum class TargetType { kNone, kCover, kStartBoard, kTutorialBoard, kTargetBoard };
  TargetType currentAimTarget_ = TargetType::kNone;
  int aimedTargetIndex_ = -1; // 狙っている的の番号 (0〜3)

  // --- 敵の射撃管理 ---
  std::vector<std::unique_ptr<EnemyProjectile>> projectiles_;
  static constexpr AreneMikanEngine::Vector3 kShootOffset = {-0.3f, 1.0f, -0.5f}; // 射撃位置のオフセット
  float shootTimer_ = 0.0f;
  static constexpr float kShootInterval = 3.0f; // 発射間隔（3秒）
  int nextShootTargetIndex_ = 0;       //次に撃つ的（0: 左, 1: 右）
  static constexpr float kEnemyBulletSpeed = 0.8f; // 弾速

  // --- 自動カバー管理 ---
  bool isAutoCovering_ = false; // 自動カバー中フラグ
  static constexpr float kAutoCoverDistance = 8.0f; // 自動カバーを発動する接近距離（8m）

  // --- アニメーション用 ---
  static constexpr float kTargetFallSpeed = 4.0f; // 倒れる角速度（0.4秒で倒れ切る）
  static constexpr float kTargetRiseSpeed = 2.0f; // 起き上がる角速度（0.8秒で起き上がる）
  static constexpr float kTargetWaitDuration = 2.0f; // 倒れてから復帰するまでの待ち時間（2秒）

  // --- デモ遷移管理 ---
  float idleTimer_ = 0.0f;
  bool isStartingDemo_ = false;
  AreneMikanEngine::Vector2 demoCursorPos_ = { 640.0f, 360.0f };
  AreneMikanEngine::Vector2 lastRecordedMousePos_ = { 0.0f, 0.0f };
  static constexpr float kDemoIdleTimeout = 10.0f; // 10秒無入力でデモへ

  // --- チュートリアル管理 ---
  std::unique_ptr<TutorialController> tutorialController_;
  std::unique_ptr<ShootingHUD> tutorialHud_;
  std::unique_ptr<ShootingPlayerController> tutorialPlayerController_;
  std::unique_ptr<ShootingEffectManager> tutorialEffectManager_;
  std::unique_ptr<AreneMikanEngine::Sprite> tutorialStepControlSprite_;
  std::unique_ptr<AreneMikanEngine::Sprite> tutorialTextSprite_;
  struct TutorialTextSpriteSettings {
    AreneMikanEngine::Vector2 translate_ = {250.0f, 200.0f};
    AreneMikanEngine::Vector2 scale_ = {400.0f, 200.0f};
  };
  TutorialTextSpriteSettings tutorialTextSpriteSettings_;
  bool isTutorialUiActive_ = false;
  bool showTutorialStepControl_ = false;
  bool showTutorialText_ = false;
  float tutorialControlAlpha_ = 0.0f;
  float titleUiAlpha_ = 1.0f;
  float tutorialUiAlpha_ = 0.0f;
  float tutorialTransitionTimer_ = 0.0f;
  float tutorialLifeBlinkTimer_ = 0.0f;
  float tutorialDamageGrayscale_ = 0.0f;
  float tutorialRadialBlurTimer_ = 0.0f;
  float tutorialRadialBlurStrength_ = 0.0f;
  float tutorialRandomNoiseTimer_ = 0.0f;
  float tutorialCameraShakeTimer_ = 0.0f;
  float tutorialCameraShakeDuration_ = 0.0f;
  float tutorialCameraShakeIntensity_ = 0.0f;
  AreneMikanEngine::Vector3 currentRayOrigin_{};
  AreneMikanEngine::Vector3 currentRayDir_{0.0f, 0.0f, 1.0f};
  AreneMikanEngine::Vector2 currentMousePos_{640.0f, 360.0f};
  static constexpr float kTutorialFadeDuration = 0.5f;

  // --- 退場演出用 ---
  const AreneMikanEngine::Vector3 kTransitionEdgeColor = { 0.0f, 1.0f, 0.8f };  // ディゾルブ境界の発光色
  const AreneMikanEngine::Vector4 kWireframeColor = { 0.0f, 0.9f, 1.0f, 1.0f }; // ワイヤーフレームの線色
  
  struct TransitionSettings {
      float startTime;
      float duration;
  };
  // UI
  TransitionSettings uiTransition_ = { 0.0f, 0.5f };
  // START,Target
  TransitionSettings boardTransition_ = { 0.1f, 1.0f };
  // Cover
  TransitionSettings coverTransition_ = { 0.5f, 1.0f };
  // BackWall
  TransitionSettings backWallTransition_ = { 1.0f, 1.1f };
  // Floor
  TransitionSettings floorTransition_ = { 1.3f, 1.2f };
  // Vignette暗転（床の解体開始に合わせて暗転を開始し、解体完了で完全ブラックアウト）
  TransitionSettings vignetteTransition_ = { 1.3f, 1.2f };
  const float kTargetOffset = 0.05f;
  const float kTargetMultiply = 0.08f;

#ifdef USE_IMGUI
  // ImGui用のフラグ
  bool isUpdateCameraSettings_ = false;

  bool testWireframe_ = false;
  bool testDissolve_ = true;
  float testThreshold_ = 0.0f;
  float testEdgeRange_ = 0.05f;
  AreneMikanEngine::Vector3 testEdgeColor_ = { 0.0f, 1.0f, 0.8f };
#endif

  /// パス定数

  // モデルファイルパスを保持
  // --- タイル画像をタイリングする ---
  const std::string floorModelDirectory_ = "Resources/Assets/Models/TitleScene/titleFloor";
  const std::string floorModelPath_ = "titleFloor.obj";
  const std::string backWallModelDirectory_ = "Resources/Assets/Models/TitleScene/backWall";
  const std::string backWallModelPath_ = "backWall.obj";
  const std::string playerCoverModelDirectory_ = "Resources/Assets/Models/TitleScene/playerCover";
  const std::string playerCoverModelPath_ = "playerCover.obj";
  const std::string targetCoverModelDirectory_ = "Resources/Assets/Models/TitleScene/targetCover";
  const std::string targetCoverModelPath_ = "targetCover.obj";
  // --- ここまで ---
  // --- 専用画像を利用する ---
  const std::string startBoardModelDirectory_ = "Resources/Assets/Models/TitleScene/start";
  const std::string startBoardModelPath_ = "start.obj";
  const std::string targetBoardModelDirectory_ = "Resources/Assets/Models/TitleScene/target";
  const std::string targetBoardModelPath_ = "target.obj";
  // --- ここまで ---
  // テクスチャファイルパスを保持
  const std::string tilePath_ = "tile.png";
  const std::string startBoardTexPath_ = "title/titleStart.png";
  const std::string tutorialBoardTexPath_ = "title/titleTutorial.png";
  const std::string titleTextPath_ = "title/titleText.png";
  const std::string controlPath_ = "ui/controlTitleScene.png";
  const std::string tutorialShotControlPath_ = "Tutorial/shotControl.png";
  const std::string tutorialSwitchControlPath_ = "Tutorial/switchControl.png";
  const std::string tutorialReloadControlPath_ = "Tutorial/reloadControl.png";
  const std::string tutorialHideControlPath_ = "Tutorial/hideControl.png";
  const std::string tutorialShotTextPath_ = "Tutorial/shotTutorial.png";
  const std::string tutorialDropTextPath_ = "Tutorial/dropTutorial.png";
  const std::string tutorialSwitchTextPath_ = "Tutorial/switchTutorial.png";
  const std::string tutorialReloadTextPath_ = "Tutorial/reloadTutorial.png";
  const std::string tutorialHideTextPath_ = "Tutorial/hideTutorial.png";
  const std::string tutorialJammingTextPath_ = "Tutorial/jammingTutorial.png";
  const std::string tutorialBlastTextPath_ = "Tutorial/blastTutorial.png";
  const std::string tutorialTimeTextPath_ = "Tutorial/timeTutorial.png";
  const std::string crosshairPath_ = "ui/crosshair.png";
};
