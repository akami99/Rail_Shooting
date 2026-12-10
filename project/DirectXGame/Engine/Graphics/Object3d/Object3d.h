#pragma once

#include "Types/GraphicsTypes.h"
#include "Types/LightTypes.h"

#include <d3d12.h>
#include <string>
#include <wrl/client.h>

namespace AreneMikanEngine {

// 前方宣言
class Model;
class Camera;

// 3Dオブジェクト
class Object3d {
private: // namespace省略のためのusing宣言
#pragma region using宣言

  // Microsoft::WRL::ComPtrをComPtrで省略
  template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

#pragma endregion

public: // 定数
    static const uint32_t kMaxViews = 3; // 0: Main, 1: Left, 2: Right

private: // メンバ変数
  // モデルのポインタ
  AreneMikanEngine::Model *model_ = nullptr;
  // カメラのポインタ
  AreneMikanEngine::Camera *camera_ = nullptr;

  // 個別のマテリアルバッファ
  ComPtr<ID3D12Resource> materialResource_ = nullptr;
  AreneMikanEngine::Material *materialData_ = nullptr;
  // ワイヤーフレーム用のマテリアルバッファ
  ComPtr<ID3D12Resource> wireframeMaterialResource_ = nullptr;
  AreneMikanEngine::Material *wireframeMaterialData_ = nullptr;

  // 変換行列データ
  // バッファリソース
  ComPtr<ID3D12Resource> transformationMatrixResources_[kMaxViews];
  // バッファリソース内のデータを指すポインタ
  AreneMikanEngine::TransformationMatrix *transformationMatrixData_[kMaxViews] = {nullptr};

  // Transform変数を作る
  AreneMikanEngine::Transform transform_ = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};

  // Dirty Flag パターン（World行列・逆転置行列のキャッシュ用）
  bool isWorldDirty_ = true;
  AreneMikanEngine::Matrix4x4 cachedWorldMatrix_{};
  AreneMikanEngine::Matrix4x4 cachedWorldInverseTranspose_{};

  // 上書き用テクスチャ
  std::string overrideTexturePath_;

  // UVスケール
  AreneMikanEngine::Vector2 uvScale_ = {1.0f, 1.0f};

  // 個別のディゾルブ・色設定
  bool useOverrideDissolve_ = false;
  int32_t enableDissolve_ = 0;
  float dissolveThreshold_ = 0.0f;
  float dissolveEdgeRange_ = 0.02f;
  AreneMikanEngine::Vector3 dissolveEdgeColor_ = { 1.0f, 0.4f, 0.3f };
  std::string dissolveMaskPath_;

  bool useOverrideColor_ = false;
  AreneMikanEngine::Vector4 overrideColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };

public: // メンバ関数
    ~Object3d();
  // 初期化
  void Initialize();

  // 更新
  void Update();
  // 指定したビュー用の更新
  void Update(uint32_t viewIndex, AreneMikanEngine::Camera* camera);

  // 描画処理 (デフォルトはビュー0)
  void Draw(uint32_t viewIndex = 0);
  // ワイヤーフレーム専用の描画関数（閾値や色を別指定して描けるようにする）
  void DrawWireframe(float dissolveThreshold = 0.0f,
                     const AreneMikanEngine::Vector4 &wireColor = { 0.0f, 1.0f, 0.8f, 1.0f },
                     uint32_t viewIndex = 0);

private: // 作成関数
  // マテリアルバッファの作成
  void CreateMaterialResource();

  // 変換行列バッファの作成
  void CreateTransformationMatrixResource();

public: // getter
  
  // モデルの取得
  AreneMikanEngine::Model *GetModel() const { return model_; }
  // 変換行列の取得
  const AreneMikanEngine::Transform &GetTransform() const { return transform_; }
  // 座標の取得
  const AreneMikanEngine::Vector3 &GetTranslate() const { return transform_.translate; }
  // 回転の取得
  const AreneMikanEngine::Vector3 &GetRotation() const { return transform_.rotate; }
  // スケールの取得
  const AreneMikanEngine::Vector3 &GetScale() const { return transform_.scale; }
  // UVスケールの取得
  const AreneMikanEngine::Vector2 &GetUvScale() const { return uvScale_; }

public: // setter
  // モデルの設定
  void SetModel(AreneMikanEngine::Model *model) {
    if (model_ != model) {
      model_ = model;
      isWorldDirty_ = true;
    }
  }
  void SetModel(const std::string &filepath);

  // カメラの設定
  void SetCamera(AreneMikanEngine::Camera *camera) { camera_ = camera; };

  // 座標の設定
  void SetTranslate(const AreneMikanEngine::Vector3 &translate) {
    if (transform_.translate.x != translate.x ||
        transform_.translate.y != translate.y ||
        transform_.translate.z != translate.z) {
      transform_.translate = translate;
      isWorldDirty_ = true;
    }
  }
  // 回転の設定
  void SetRotation(const AreneMikanEngine::Vector3 &rotation) {
    if (transform_.rotate.x != rotation.x ||
        transform_.rotate.y != rotation.y ||
        transform_.rotate.z != rotation.z) {
      transform_.rotate = rotation;
      isWorldDirty_ = true;
    }
  }
  // スケールの設定
  void SetScale(const AreneMikanEngine::Vector3 &scale) {
    if (transform_.scale.x != scale.x ||
        transform_.scale.y != scale.y ||
        transform_.scale.z != scale.z) {
      transform_.scale = scale;
      isWorldDirty_ = true;
    }
  }

  // 上書き用テクスチャの設定
  void SetOverrideTexturePath(const std::string &filePath) { overrideTexturePath_ = filePath; }

  // UVスケールの設定
  void SetUvScale(AreneMikanEngine::Vector2 uvScale) { uvScale_ = uvScale; }

  // 個別ディゾルブの設定
  void SetDissolveParams(int32_t enable, float threshold, float edgeRange, const AreneMikanEngine::Vector3 &edgeColor);
  void SetDissolveMaskTexture(const std::string &filePath);
  // 個別カラーの設定
  void SetColor(const AreneMikanEngine::Vector4 &color) { useOverrideColor_ = true; overrideColor_ = color; }
};

} // namespace AreneMikanEngine
