#pragma once

#include "Types/GraphicsTypes.h"

#include <d3d12.h>       // ID3D12Resource のため
#include <wrl/client.h>   // Microsoft::WRL::ComPtr のため

namespace AreneMikanEngine {

// カメラ
class Camera {
private: // メンバ変数
  AreneMikanEngine::Transform transform_{};
  // ワールド行列
  AreneMikanEngine::Matrix4x4 worldMatrix_{};
  // ビュー行列
  AreneMikanEngine::Matrix4x4 viewMatrix_{};
  // 透視投影行列
  AreneMikanEngine::Matrix4x4 projectionMatrix_{};
  // 垂直方向視野角
  float fovY_{};
  // アスペクト比
  float aspectRatio_{};
  // ニアクリップ距離
  float nearClip_{};
  // ファークリップ距離
  float farClip_{};
  // ビュープロジェクション行列
  AreneMikanEngine::Matrix4x4 viewProjectionMatrix_{};
  // 定数バッファ
  Microsoft::WRL::ComPtr<ID3D12Resource> constBuffer_;
  // 定数バッファのデータポインタ
  AreneMikanEngine::CameraForGPU *constData_ = nullptr;

  bool isMapped_ = false;

protected: // 派生クラスと共有する行列・定数バッファ更新
  void UpdateProjectionAndConstantBuffer(const AreneMikanEngine::Matrix4x4& worldMatrix, const AreneMikanEngine::Matrix4x4& viewMatrix);

public: // メンバ関数
  // コンストラクタ
  Camera();
  virtual ~Camera();
  // コピー禁止にする（これを追加）
  Camera(const Camera&) = delete;
  Camera& operator=(const Camera&) = delete;

  // 初期化関数
  virtual void Initialize();

  // 更新
  virtual void Update();

  // getter

  // GPU上のアドレスを取得するゲッター
  D3D12_GPU_VIRTUAL_ADDRESS GetConstantBufferGPUVirtualAddress() const {
      return constBuffer_->GetGPUVirtualAddress();
  }
  // ワールド行列の取得
  const AreneMikanEngine::Matrix4x4 &GetWorldMatrix() const { return worldMatrix_; }
  // ビュー行列の取得
  const AreneMikanEngine::Matrix4x4 &GetViewMatrix() const { return viewMatrix_; }
  // 透視投影行列の取得
  const AreneMikanEngine::Matrix4x4 &GetProjectionMatrix() const { return projectionMatrix_; }
  // ビュープロジェクション行列の取得
  const AreneMikanEngine::Matrix4x4 &GetViewProjectionMatrix() const {
    return viewProjectionMatrix_;
  }
  // ワールド座標をスクリーン座標へ投影（カメラ前面・深度範囲内のとき true）
  bool TryWorldToScreen(const AreneMikanEngine::Vector3& worldPos, float clientWidth, float clientHeight, AreneMikanEngine::Vector2& outScreenPos) const;
  // 回転の取得
  const AreneMikanEngine::Vector3 &GetRotate() const { return transform_.rotate; }
  // 座標の取得
  const AreneMikanEngine::Vector3 &GetTranslate() const { return transform_.translate; }

  // setter

  // 回転の設定
  void SetRotate(const AreneMikanEngine::Vector3 &rotate) { transform_.rotate = rotate; }
  // 座標の設定
  void SetTranslate(const AreneMikanEngine::Vector3 &translate) {
    transform_.translate = translate;
  }
  // 垂直方向視野角の設定
  void SetFovY(float fovY) { fovY_ = fovY; }
  // アスペクト比の設定
  void SetAspectRatio(float aspectRatio) { aspectRatio_ = aspectRatio; }
  // ニアクリップ距離の設定
  void SetNearClip_(float nearClip) { nearClip_ = nearClip; }
  // ファークリップ距離の設定
  void SetFarClip(float farClip) { farClip_ = farClip; }
};

} // namespace AreneMikanEngine
