#include "LightManager.h"
#include "DX12Context.h" // CreateBufferResourceを使うため

#include <cmath>
#include <numbers>

namespace AreneMikanEngine {

namespace {
template <typename T>
void CreateMappedLightBuffer(
    Microsoft::WRL::ComPtr<ID3D12Resource>& resource,
    T*& mapped,
    const T& defaultData) {
    resource = DX12Context::GetInstance()->CreateBufferResource(sizeof(T));
    resource->Map(0, nullptr, reinterpret_cast<void**>(&mapped));
    *mapped = defaultData;
}
} // namespace

std::unique_ptr<LightManager> LightManager::instance_ = nullptr;

LightManager* LightManager::GetInstance() {
    if (instance_ == nullptr) {
        instance_ = std::make_unique<LightManager>(Token{});
    }
    return instance_.get();
}

void LightManager::Destroy() {
    instance_.reset();
}

LightManager::LightManager(Token) {
    // コンストラクタ
}

void LightManager::Initialize() {
  const DirectionalLight defaultDirectional{
      {1.0f, 1.0f, 1.0f, 1.0f},
      {0.0f, -1.0f, 0.0f},
      0.0f,
      1.0f
  };
  const PointLight defaultPoint{
      {1.0f, 1.0f, 1.0f, 1.0f},
      {0.0f, 2.0f, 0.0f},
      1.0f,
      10.0f,
      1.0f,
      {0.0f, 0.0f}
  };
  const SpotLight defaultSpot{
      {1.0f, 1.0f, 1.0f, 1.0f},
      {2.0f, 1.25f, 0.0f},
      4.0f,
      {-1.0f, -1.0f, 0.0f},
      7.0f,
      2.0f,
      std::cosf(std::numbers::pi_v<float> / 3.0f),
      std::cosf(std::numbers::pi_v<float> / 4.0f),
      0.0f
  };

  CreateMappedLightBuffer(directionalResource_, directionalData_, defaultDirectional);
  CreateMappedLightBuffer(pointResource_, pointData_, defaultPoint);
  CreateMappedLightBuffer(spotResource_, spotData_, defaultSpot);
}

void LightManager::Finalize() {
  // インスタンスの解放
  instance_.reset();
}

void LightManager::Update() {
    // スポットライトの0除算防止調整
      // cosAngle と cosFalloffStart が近すぎるとシェーダーで 1.0f / 0.0f が起きてしまう
    const float epsilon = 0.0001f;

    if (spotData_->cosFalloffStart <= spotData_->cosAngle + epsilon) {
        // FalloffStartは常にAngleより少しだけ大きく（内側に）設定されるように強制する
        // ※ cosなので、角度が小さいほど値が大きいことに注意
        spotData_->cosFalloffStart = spotData_->cosAngle + epsilon;
    }

    // 必要であれば、cosの範囲(0~1)にクランプする処理もここで行う
    // spotData_->cosAngle = std::clamp(spotData_->cosAngle, 0.0f, 1.0f);
}

void LightManager::Draw() {
    // 平行光源 (RootParameter Index 3)
    DX12Context::GetInstance()->GetCommandList()->SetGraphicsRootConstantBufferView(
        3, directionalResource_->GetGPUVirtualAddress());

    // 点光源 (RootParameter Index 5)
    DX12Context::GetInstance()->GetCommandList()->SetGraphicsRootConstantBufferView(
        5, pointResource_->GetGPUVirtualAddress());

    // スポットライト (RootParameter Index 6)
    DX12Context::GetInstance()->GetCommandList()->SetGraphicsRootConstantBufferView(
        6, spotResource_->GetGPUVirtualAddress());
}

} // namespace AreneMikanEngine
