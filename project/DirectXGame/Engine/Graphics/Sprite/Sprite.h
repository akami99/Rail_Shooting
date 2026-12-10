#pragma once

#include <cstdint>
#include <d3d12.h>
#include <memory>
#include <wrl/client.h>
#include <string>

#include "../../Core/Utility/Math/MathTypes.h"
#include "Types/GraphicsTypes.h"


namespace AreneMikanEngine {

// スプライト
class Sprite {
private: // namespace省略のためのusing宣言
#pragma region using宣言

  // Microsoft::WRL::ComPtrをComPtrで省略
  template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

#pragma endregion

private: // メンバ変数

  // 頂点データ
  // バッファリソース
  ComPtr<ID3D12Resource> vertexResource_ = nullptr;
  ComPtr<ID3D12Resource> indexResource_ = nullptr;
  // バッファリソース内のデータを指すポインタ
  AreneMikanEngine::VertexData *vertexData_ = nullptr;
  uint32_t *indexData_ = nullptr;
  // バッファリソースの使い道を捕捉するバッファビュー
  D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
  D3D12_INDEX_BUFFER_VIEW indexBufferView_{};

  // マテリアルデータ
  // バッファリソース
  ComPtr<ID3D12Resource> materialResource_ = nullptr;
  // バッファリソース内のデータを指すポインタ
  AreneMikanEngine::Material *materialData_ = nullptr;

  // 変換行列データ
  // バッファリソース
  ComPtr<ID3D12Resource> transformationMatrixResource_ = nullptr;
  // バッファリソース内のデータを指すポインタ
  AreneMikanEngine::TransformationMatrix *transformationMatrixData_ = nullptr;

  // スプライトの座標
  AreneMikanEngine::Vector2 translate_{0.0f, 0.0f};
  // 回転
  float rotation_ = 0.0f;
  // スケール
  AreneMikanEngine::Vector2 scale_{640.0f, 640.0f};

  // UV変換行列
  AreneMikanEngine::Transform uvTransform_{
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};

  // テクスチャファイルパス
  std::string textureFilePath_;

  // アンカーポイント
  AreneMikanEngine::Vector2 anchorPoint_ = {0.0f, 0.0f};
  // 左右フリップ
  bool isFlipX_ = false;
  // 上下フリップ
  bool isFlipY_ = false;
  // テクスチャ左上座標
  AreneMikanEngine::Vector2 textureLeftTop_ = {0.0f, 0.0f};
  // テクスチャ切り出しサイズ
  AreneMikanEngine::Vector2 textureSize_ = {100.0f, 100.0f};

  // カスタムSRV使用フラグ
  bool useCustomSrv_ = false;
  uint32_t srvIndex_ = 0;

  // Dissolveマスク用テクスチャパス
  std::string dissolveMaskFilePath_ = "masks/noise0.png";

  // Dirty Flag パターン（頂点・変換行列の再計算抑制）
  bool isDirty_ = true;

public: // メンバ関数
  // 初期化
  void Initialize(const std::string &filePath);

  // 更新処理
  void Update();

  // 描画処理
  void Draw();

  // 生成＋初期設定をまとめたヘルパー
  static std::unique_ptr<Sprite> Create(
      const std::string& texturePath,
      AreneMikanEngine::Vector2 translate = { 0.0f, 0.0f },
      AreneMikanEngine::Vector2 scale = { -1.0f, -1.0f },
      const AreneMikanEngine::Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f },
      AreneMikanEngine::Vector2 anchorPoint = { 0.0f, 0.0f }) {
    auto sprite = std::make_unique<Sprite>();
    sprite->Initialize(texturePath);
    sprite->SetAnchorPoint(anchorPoint);
    sprite->SetTranslate(translate);
    if (scale.x >= 0.0f && scale.y >= 0.0f) {
      sprite->SetScale(scale);
    }
    sprite->SetColor(color);
    return sprite;
  }

  // getter

  // 座標の取得
  const AreneMikanEngine::Vector2 &GetTranslate() const { return translate_; }
  // 回転の取得
  const float &GetRotation() const { return rotation_; }
  // スケールの取得
  const AreneMikanEngine::Vector2 &GetScale() const { return scale_; }
  // 　色の取得
  const AreneMikanEngine::Vector4 &GetColor() const { return materialData_->color; }
  // UV座標の取得
  const AreneMikanEngine::Vector3 &GetUvTranslate() const { return uvTransform_.translate; }
  // UV回転の取得
  const AreneMikanEngine::Vector3 &GetUvRotation() const { return uvTransform_.rotate; }
  // UVスケールの取得
  const AreneMikanEngine::Vector3 &GetUvScale() const { return uvTransform_.scale; }
  // アンカーポイントの取得
  const AreneMikanEngine::Vector2 &GetAnchorPoint() const { return anchorPoint_; }
  // 左右フリップの取得
  const bool &GetFlipX() const { return isFlipX_; }
  // 上下フリップの取得
  const bool &GetFlipY() const { return isFlipY_; }
  // テクスチャ左上座標の取得
  const AreneMikanEngine::Vector2 &GetTextureLeftTop() const { return textureLeftTop_; }
  // テクスチャ切り出しサイズの取得
  const AreneMikanEngine::Vector2 &GetTextureSize() const { return textureSize_; }

  // バッファビューの取得
  const D3D12_VERTEX_BUFFER_VIEW &GetVBV() const { return vertexBufferView_; }
  const D3D12_INDEX_BUFFER_VIEW &GetIBV() const { return indexBufferView_; }

  // setter

  // 座標の設定
  void SetTranslate(AreneMikanEngine::Vector2 translate) {
    if (translate_.x != translate.x || translate_.y != translate.y) {
      translate_ = translate;
      isDirty_ = true;
    }
  }
  // 回転の設定
  void SetRotation(float rotation) {
    if (rotation_ != rotation) {
      rotation_ = rotation;
      isDirty_ = true;
    }
  }
  // スケールの設定
  void SetScale(AreneMikanEngine::Vector2 scale) {
    if (scale_.x != scale.x || scale_.y != scale.y) {
      scale_ = scale;
      isDirty_ = true;
    }
  }
  // 色の設定
  void SetColor(const AreneMikanEngine::Vector4 &color) { materialData_->color = color; }
  // UV座標の設定
  void SetUvTranslate(const AreneMikanEngine::Vector3 &uvTranslate) {
    if (uvTransform_.translate.x != uvTranslate.x ||
        uvTransform_.translate.y != uvTranslate.y ||
        uvTransform_.translate.z != uvTranslate.z) {
      uvTransform_.translate = uvTranslate;
      isDirty_ = true;
    }
  }
  // UV回転の設定
  void SetUvRotation(const AreneMikanEngine::Vector3 &uvRotation) {
    if (uvTransform_.rotate.x != uvRotation.x ||
        uvTransform_.rotate.y != uvRotation.y ||
        uvTransform_.rotate.z != uvRotation.z) {
      uvTransform_.rotate = uvRotation;
      isDirty_ = true;
    }
  }
  // UVスケールの設定
  void SetUvScale(const AreneMikanEngine::Vector3 &uvScale) {
    if (uvTransform_.scale.x != uvScale.x ||
        uvTransform_.scale.y != uvScale.y ||
        uvTransform_.scale.z != uvScale.z) {
      uvTransform_.scale = uvScale;
      isDirty_ = true;
    }
  }
  // テクスチャを設定するためのセッター
  void SetTexture(const std::string &filePath);
  // SRVインデックスを直接設定するためのセッター
  void SetTexture(uint32_t srvIndex);
  // アンカーポイントの設定
  void SetAnchorPoint(AreneMikanEngine::Vector2 anchorPoint) {
    if (anchorPoint_.x != anchorPoint.x || anchorPoint_.y != anchorPoint.y) {
      anchorPoint_ = anchorPoint;
      isDirty_ = true;
    }
  }
  // 左右フリップの設定
  void SetFlipX(bool isFlipX) {
    if (isFlipX_ != isFlipX) {
      isFlipX_ = isFlipX;
      isDirty_ = true;
    }
  }
  // 上下フリップの設定
  void SetFlipY(bool isFlipY) {
    if (isFlipY_ != isFlipY) {
      isFlipY_ = isFlipY;
      isDirty_ = true;
    }
  }
  // テクスチャ左上座標の設定
  void SetTextureLeftTop(AreneMikanEngine::Vector2 textureLeftTop) {
    if (textureLeftTop_.x != textureLeftTop.x || textureLeftTop_.y != textureLeftTop.y) {
      textureLeftTop_ = textureLeftTop;
      isDirty_ = true;
    }
  }
  // テクスチャ切り出しサイズの設定
  void SetTextureSize(AreneMikanEngine::Vector2 textureSize) {
    if (textureSize_.x != textureSize.x || textureSize_.y != textureSize.y) {
      textureSize_ = textureSize;
      isDirty_ = true;
    }
  }

  // Dissolveの設定
  void SetDissolveMaskTexture(const std::string &filePath);
  void SetDissolveParams(int32_t enable, float threshold, float edgeRange, const AreneMikanEngine::Vector3 &edgeColor);

  // Dissolveのゲッター
  int32_t GetDissolveEnable() const { return materialData_ ? materialData_->enableDissolve : 0; }
  float GetDissolveThreshold() const { return materialData_ ? materialData_->dissolveThreshold : 0.0f; }
  float GetDissolveEdgeRange() const { return materialData_ ? materialData_->dissolveEdgeRange : 0.0f; }
  AreneMikanEngine::Vector3 GetDissolveEdgeColor() const { return materialData_ ? materialData_->dissolveEdgeColor : AreneMikanEngine::Vector3{0.0f,0.0f,0.0f}; }
  const std::string& GetDissolveMaskTexturePath() const { return dissolveMaskFilePath_; }

private: // メンバ関数
  // 頂点バッファとインデックスバッファの作成
  void CreateBufferResource();

  // マテリアルバッファの作成
  void CreateMaterialResource();

  // 変換行列バッファの作成
  void CreateTransformationMatrixResource();

  // テクスチャサイズをイメージに合わせる
  void AdjustTextureSize();
};

} // namespace AreneMikanEngine
