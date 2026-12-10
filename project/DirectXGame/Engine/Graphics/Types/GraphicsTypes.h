#pragma once

#include <cstdint>

#include "../Math/MathTypes.h"

#ifndef GRAPHICS_TYPES_H
#define GRAPHICS_TYPES_H

namespace AreneMikanEngine {

// 頂点データの構造体
struct VertexData {
  Vector4 position; // ワールド座標系での位置
  Vector2 texcoord; // UV座標
  Vector3 normal;   // 法線ベクトル
}; // 16+8+12=36バイト。float*4+float*2+float*3

// Skybox用頂点（位置のみ。CubeMapのサンプリングベクトルとして使うのでUV/法線不要）
struct SkyboxVertex {
    Vector4 position; // float4
};

// 変換行列を構成するための構造体(s,r,t)
struct Transform {
  Vector3 scale;     // スケーリング
  Vector3 rotate;    // 回転
  Vector3 translate; // 平行移動
}; // Vector3*3=36バイト

// マテリアルの構造体
struct Material {
  Vector4 color;          // マテリアルの色
  int32_t enableLighting; // ライティングの有効・無効フラグ
  float shininess;        // 光沢度
  float environmentCoefficient; // 環境マップ係数
  float padding[1];       // パディング
  Matrix4x4 uvTransform;  // UV変換行列

  // Ring / Particle 特殊効果用
  Vector4 innerColor;
  Vector4 outerColor;
  float fadeStartAlpha;
  float fadeEndAlpha;
  float fadeRange;
  int32_t isUvSwap;
  int32_t isRing;
  int32_t isCylinder;
  float alphaReference;
  float padding2[1];

  // Dissolve用
  int32_t enableDissolve;    // 1:有効, 0:無効
  float dissolveThreshold;   // 閾値
  float dissolveEdgeRange;   // エッジの太さ
  float dissolvePadding;     // パディング
  Vector3 dissolveEdgeColor; // エッジの発光色
  float dissolvePadding2;    // パディング
};

// 変換行列をまとめた構造体
struct TransformationMatrix {
  Matrix4x4 WVP;   // ワールドビュー射影行列
  Matrix4x4 World; // ワールド行列
  Matrix4x4 WorldInverseTranspose; // ワールド行列の逆行列の転置行列
}; // Matrix4x4*2=128バイト

// Camera用の構造体(16バイト)
struct CameraForGPU {
  Vector3 worldPosition; // カメラのワールド座標
  float padding;          // 4バイトのアライメントを確保するためのパディング
};

} // namespace AreneMikanEngine

#endif // GRAPHICS_TYPES_H