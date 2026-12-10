#include "../Functions/MathUtils.h"

#include <algorithm> // clamp
#include <cassert>   // assert
#include <cmath>     // sqrtf

namespace AreneMikanEngine {
namespace MathUtils {
// 基本的なベクトル演算

// ベクトルの加算
Vector3 Add(const Vector3 &v1, const Vector3 &v2) {
  Vector3 result;
  result.x = v1.x + v2.x;
  result.y = v1.y + v2.y;
  result.z = v1.z + v2.z;
  return result;
}

// ベクトルの減算
Vector3 Subtract(const Vector3 &v1, const Vector3 &v2) {
  Vector3 result;
  result.x = v1.x - v2.x;
  result.y = v1.y - v2.y;
  result.z = v1.z - v2.z;
  return result;
}

// ベクトルの積（要素ごとの積）
Vector3 Multiply(const Vector3 &v1, const Vector3 &v2) {
  Vector3 result;
  result.x = v1.x * v2.x;
  result.y = v1.y * v2.y;
  result.z = v1.z * v2.z;
  return result;
}

// 内積
float Dot(const Vector3 &v1, const Vector3 &v2) {
  float result;
  result = v1.x * v2.x + v1.y * v2.y + v1.z * v2.z;
  return result;
}

// クロス積
Vector3 Cross(const Vector3 &v1, const Vector3 &v2) {
  Vector3 result{};
  result.x = (v1.y * v2.z) - (v1.z * v2.y);
  result.y = (v1.z * v2.x) - (v1.x * v2.z);
  result.z = (v1.x * v2.y) - (v1.y * v2.x);
  return result;
}

// 長さ（ノルム）
float Length(const Vector3 &v) {
  float result;
  result = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
  return result;
}

// 距離の二乗を計算する関数（ルート計算を省くことで高速化）
float LengthSq(const Vector3 &v) {
  float result;
  result = v.x * v.x + v.y * v.y + v.z * v.z;
  return result;
}

// 正規化
Vector3 Normalize(const Vector3 &v) {
  Vector3 result;
  float length = Length(v);
  if (length != 0) {
    result.x = v.x / length;
    result.y = v.y / length;
    result.z = v.z / length;
  } else {
    result.x = 0;
    result.y = 0;
    result.z = 0;
  }
  return result;
}

// 垂直なベクトルを求める関数
Vector3 Perpendicular(const Vector3 &vector) {
  if (vector.x != 0.0f || vector.y != 0.0f) {
    return {-vector.y, vector.x, 0.0f};
  }
  return {0.0f, -vector.z, vector.y};
}

// 反射ベクトルを求める関数
Vector3 Reflect(const Vector3 &input, const Vector3 &normal) {
  Vector3 normalizedNormal = Normalize(normal);
  float dotProduct = Dot(input, normalizedNormal);
  Vector3 result;
  result.x = input.x - 2 * dotProduct * normalizedNormal.x;
  result.y = input.y - 2 * dotProduct * normalizedNormal.y;
  result.z = input.z - 2 * dotProduct * normalizedNormal.z;
  return result;
}

// Vector3をAABB内にクランプし、AABB上の最も近い点を求める
Vector3 GetClosestPointOnAABB(const AABB &aabb, const Vector3 &point) {
  Vector3 closestPoint;
  // X軸
  closestPoint.x = std::clamp(point.x, aabb.min.x, aabb.max.x);
  // Y軸
  closestPoint.y = std::clamp(point.y, aabb.min.y, aabb.max.y);
  // Z軸
  closestPoint.z = std::clamp(point.z, aabb.min.z, aabb.max.z);

  return closestPoint;
}

// 球との衝突判定を行う関数
bool IsCollision(const Sphere &sphere, const Plane &plane) {
  // 平面の法線ベクトルを正規化
  Vector3 normal = Normalize(plane.normal);
  // 球の中心から平面までの距離を計算
  float distance = Dot(plane.normal, sphere.center) + plane.distance;
  // 球の半径と平面までの距離を比較
  return distance <= sphere.radius;
}

// AABBとVector3（点）の衝突判定関数
bool IsCollision(const AABB &aabb, const Vector3 &point) {
  // 点の各座標がAABBの対応する軸のminとmaxの間にあるかを確認する
  if (point.x >= aabb.min.x && point.x <= aabb.max.x && point.y >= aabb.min.y &&
      point.y <= aabb.max.y && point.z >= aabb.min.z && point.z <= aabb.max.z) {
    return true; // 衝突（点が入っている）
  }
  return false; // 衝突していない
}

// AABBとSphereの衝突判定関数
bool IsCollision(const AABB &aabb, const Sphere &sphere) {
  // 1. AABB上の、Sphereの中心に最も近い点 Q を見つける
  Vector3 closestPoint = GetClosestPointOnAABB(aabb, sphere.center);

  // 2. 最も近い点 Q と Sphereの中心 P の距離の二乗を計算する
  // P = sphere.center, Q = closestPoint
  Vector3 vectorQP = sphere.center - closestPoint;
  float distanceSq = LengthSq(vectorQP);

  // 3. 距離の二乗が、半径の二乗以下であれば衝突
  // ルート計算(sqrt)を省くことで処理を高速化
  float radiusSq = sphere.radius * sphere.radius;

  return distanceSq <= radiusSq;
}

// AABBとAABBの衝突判定関数
bool IsCollision(const AABB &aabb1, const AABB &aabb2) {
  // AABBの衝突判定は、各軸での重なりを確認する
  if (aabb1.max.x >= aabb2.min.x && aabb1.min.x <= aabb2.max.x &&
      aabb1.max.y >= aabb2.min.y && aabb1.min.y <= aabb2.max.y &&
      aabb1.max.z >= aabb2.min.z && aabb1.min.z <= aabb2.max.z) {
    return true; // 衝突している
  }
  return false; // 衝突していない
}

// ベクトルを法線方向に投影する関数
Vector3 Project(const Vector3 &vector, const Vector3 &normal) {
  // ベクトルを法線方向に投影する
  float dotProduct = Dot(vector, normal);
  return normal * dotProduct;
}

// 基本的な行列演算

// 4x4行列の加算
Matrix4x4 Add(const Matrix4x4 &m1, const Matrix4x4 &m2) {
  Matrix4x4 result;
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      result.m[i][j] = m1.m[i][j] + m2.m[i][j];
    }
  }
  return result;
}

// 4x4行列の減算
Matrix4x4 Subtract(const Matrix4x4 &m1, const Matrix4x4 &m2) {
  Matrix4x4 result;
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      result.m[i][j] = m1.m[i][j] - m2.m[i][j];
    }
  }
  return result;
}

// 4x4行列の積
Matrix4x4 Multiply(const Matrix4x4 &m1, const Matrix4x4 &m2) {
  Matrix4x4 result;
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      result.m[i][j] = 0;
      for (int k = 0; k < 4; k++) {
        result.m[i][j] += m1.m[i][k] * m2.m[k][j];
      }
    }
  }
  return result;
}

// 逆行列
Matrix4x4 Inverse(const Matrix4x4 &m) {
  Matrix4x4 result;
  float determinant = 0;
  // 行列式を計算
  determinant = m.m[0][0] * m.m[1][1] * m.m[2][2] * m.m[3][3] +
                m.m[0][0] * m.m[1][2] * m.m[2][3] * m.m[3][1] +
                m.m[0][0] * m.m[1][3] * m.m[2][1] * m.m[3][2] -
                m.m[0][0] * m.m[1][3] * m.m[2][2] * m.m[3][1] -
                m.m[0][0] * m.m[1][2] * m.m[2][1] * m.m[3][3] -
                m.m[0][0] * m.m[1][1] * m.m[2][3] * m.m[3][2] -
                m.m[0][1] * m.m[1][0] * m.m[2][2] * m.m[3][3] -
                m.m[0][2] * m.m[1][0] * m.m[2][3] * m.m[3][1] -
                m.m[0][3] * m.m[1][0] * m.m[2][1] * m.m[3][2] +
                m.m[0][3] * m.m[1][0] * m.m[2][2] * m.m[3][1] +
                m.m[0][2] * m.m[1][0] * m.m[2][1] * m.m[3][3] +
                m.m[0][1] * m.m[1][0] * m.m[2][3] * m.m[3][2] +
                m.m[0][1] * m.m[1][2] * m.m[2][0] * m.m[3][3] +
                m.m[0][2] * m.m[1][3] * m.m[2][0] * m.m[3][1] +
                m.m[0][3] * m.m[1][1] * m.m[2][0] * m.m[3][2] -
                m.m[0][3] * m.m[1][2] * m.m[2][0] * m.m[3][1] -
                m.m[0][2] * m.m[1][1] * m.m[2][0] * m.m[3][3] -
                m.m[0][1] * m.m[1][3] * m.m[2][0] * m.m[3][2] -
                m.m[0][1] * m.m[1][2] * m.m[2][3] * m.m[3][0] -
                m.m[0][2] * m.m[1][3] * m.m[2][1] * m.m[3][0] -
                m.m[0][3] * m.m[1][1] * m.m[2][2] * m.m[3][0] +
                m.m[0][3] * m.m[1][2] * m.m[2][1] * m.m[3][0] +
                m.m[0][2] * m.m[1][1] * m.m[2][3] * m.m[3][0] +
                m.m[0][1] * m.m[1][3] * m.m[2][2] * m.m[3][0];

  // 逆行列を計算
  result.m[0][0] =
      (m.m[1][1] * m.m[2][2] * m.m[3][3] + m.m[1][2] * m.m[2][3] * m.m[3][1] +
       m.m[1][3] * m.m[2][1] * m.m[3][2] - m.m[1][3] * m.m[2][2] * m.m[3][1] -
       m.m[1][2] * m.m[2][1] * m.m[3][3] - m.m[1][1] * m.m[2][3] * m.m[3][2]) /
      determinant;
  result.m[0][1] =
      (-m.m[0][1] * m.m[2][2] * m.m[3][3] - m.m[0][2] * m.m[2][3] * m.m[3][1] -
       m.m[0][3] * m.m[2][1] * m.m[3][2] + m.m[0][3] * m.m[2][2] * m.m[3][1] +
       m.m[0][2] * m.m[2][1] * m.m[3][3] + m.m[0][1] * m.m[2][3] * m.m[3][2]) /
      determinant;
  result.m[0][2] =
      (m.m[0][1] * m.m[1][2] * m.m[3][3] + m.m[0][2] * m.m[1][3] * m.m[3][1] +
       m.m[0][3] * m.m[1][1] * m.m[3][2] - m.m[0][3] * m.m[1][2] * m.m[3][1] -
       m.m[0][2] * m.m[1][1] * m.m[3][3] - m.m[0][1] * m.m[1][3] * m.m[3][2]) /
      determinant;
  result.m[0][3] =
      (-m.m[0][1] * m.m[1][2] * m.m[2][3] - m.m[0][2] * m.m[1][3] * m.m[2][1] -
       m.m[0][3] * m.m[1][1] * m.m[2][2] + m.m[0][3] * m.m[1][2] * m.m[2][1] +
       m.m[0][2] * m.m[1][1] * m.m[2][3] + m.m[0][1] * m.m[1][3] * m.m[2][2]) /
      determinant;

  result.m[1][0] =
      (-m.m[1][0] * m.m[2][2] * m.m[3][3] - m.m[1][2] * m.m[2][3] * m.m[3][0] -
       m.m[1][3] * m.m[2][0] * m.m[3][2] + m.m[1][3] * m.m[2][2] * m.m[3][0] +
       m.m[1][2] * m.m[2][0] * m.m[3][3] + m.m[1][0] * m.m[2][3] * m.m[3][2]) /
      determinant;
  result.m[1][1] =
      (m.m[0][0] * m.m[2][2] * m.m[3][3] + m.m[0][2] * m.m[2][3] * m.m[3][0] +
       m.m[0][3] * m.m[2][0] * m.m[3][2] - m.m[0][3] * m.m[2][2] * m.m[3][0] -
       m.m[0][2] * m.m[2][0] * m.m[3][3] - m.m[0][0] * m.m[2][3] * m.m[3][2]) /
      determinant;
  result.m[1][2] =
      (-m.m[0][0] * m.m[1][2] * m.m[3][3] - m.m[0][2] * m.m[1][3] * m.m[3][0] -
       m.m[0][3] * m.m[1][0] * m.m[3][2] + m.m[0][3] * m.m[1][2] * m.m[3][0] +
       m.m[0][2] * m.m[1][0] * m.m[3][3] + m.m[0][0] * m.m[1][3] * m.m[3][2]) /
      determinant;
  result.m[1][3] =
      (m.m[0][0] * m.m[1][2] * m.m[2][3] + m.m[0][2] * m.m[1][3] * m.m[2][0] +
       m.m[0][3] * m.m[1][0] * m.m[2][2] - m.m[0][3] * m.m[1][2] * m.m[2][0] -
       m.m[0][2] * m.m[1][0] * m.m[2][3] - m.m[0][0] * m.m[1][3] * m.m[2][2]) /
      determinant;

  result.m[2][0] =
      (m.m[1][0] * m.m[2][1] * m.m[3][3] + m.m[1][1] * m.m[2][3] * m.m[3][0] +
       m.m[1][3] * m.m[2][0] * m.m[3][1] - m.m[1][3] * m.m[2][1] * m.m[3][0] -
       m.m[1][1] * m.m[2][0] * m.m[3][3] - m.m[1][0] * m.m[2][3] * m.m[3][1]) /
      determinant;
  result.m[2][1] =
      (-m.m[0][0] * m.m[2][1] * m.m[3][3] - m.m[0][1] * m.m[2][3] * m.m[3][0] -
       m.m[0][3] * m.m[2][0] * m.m[3][1] + m.m[0][3] * m.m[2][1] * m.m[3][0] +
       m.m[0][1] * m.m[2][0] * m.m[3][3] + m.m[0][0] * m.m[2][3] * m.m[3][1]) /
      determinant;
  result.m[2][2] =
      (m.m[0][0] * m.m[1][1] * m.m[3][3] + m.m[0][1] * m.m[1][3] * m.m[3][0] +
       m.m[0][3] * m.m[1][0] * m.m[3][1] - m.m[0][3] * m.m[1][1] * m.m[3][0] -
       m.m[0][1] * m.m[1][0] * m.m[3][3] - m.m[0][0] * m.m[1][3] * m.m[3][1]) /
      determinant;
  result.m[2][3] =
      (-m.m[0][0] * m.m[1][1] * m.m[2][3] - m.m[0][1] * m.m[1][3] * m.m[2][0] -
       m.m[0][3] * m.m[1][0] * m.m[2][1] + m.m[0][3] * m.m[1][1] * m.m[2][0] +
       m.m[0][1] * m.m[1][0] * m.m[2][3] + m.m[0][0] * m.m[1][3] * m.m[2][1]) /
      determinant;

  result.m[3][0] =
      (-m.m[1][0] * m.m[2][1] * m.m[3][2] - m.m[1][1] * m.m[2][2] * m.m[3][0] -
       m.m[1][2] * m.m[2][0] * m.m[3][1] + m.m[1][2] * m.m[2][1] * m.m[3][0] +
       m.m[1][1] * m.m[2][0] * m.m[3][2] + m.m[1][0] * m.m[2][2] * m.m[3][1]) /
      determinant;
  result.m[3][1] =
      (m.m[0][0] * m.m[2][1] * m.m[3][2] + m.m[0][1] * m.m[2][2] * m.m[3][0] +
       m.m[0][2] * m.m[2][0] * m.m[3][1] - m.m[0][2] * m.m[2][1] * m.m[3][0] -
       m.m[0][1] * m.m[2][0] * m.m[3][2] - m.m[0][0] * m.m[2][2] * m.m[3][1]) /
      determinant;
  result.m[3][2] =
      (-m.m[0][0] * m.m[1][1] * m.m[3][2] - m.m[0][1] * m.m[1][2] * m.m[3][0] -
       m.m[0][2] * m.m[1][0] * m.m[3][1] + m.m[0][2] * m.m[1][1] * m.m[3][0] +
       m.m[0][1] * m.m[1][0] * m.m[3][2] + m.m[0][0] * m.m[1][2] * m.m[3][1]) /
      determinant;
  result.m[3][3] =
      (m.m[0][0] * m.m[1][1] * m.m[2][2] + m.m[0][1] * m.m[1][2] * m.m[2][0] +
       m.m[0][2] * m.m[1][0] * m.m[2][1] - m.m[0][2] * m.m[1][1] * m.m[2][0] -
       m.m[0][1] * m.m[1][0] * m.m[2][2] - m.m[0][0] * m.m[1][2] * m.m[2][1]) /
      determinant;

  return result;
}

Matrix4x4 Transpose(const Matrix4x4 &m) {
  Matrix4x4 result;
  for (int i = 0; i < 4; ++i) {
    for (int j = 0; j < 4; ++j) {
      // 行(i)と列(j)を入れ替える
      result.m[i][j] = m.m[j][i];
    }
  }
  return result;
}

// スカラー倍

// スカラーとベクトルの積
Vector3 Multiply(float scalar, const Vector3 &vector) {
  Vector3 result = {};
  result.x = scalar * vector.x;
  result.y = scalar * vector.y;
  result.z = scalar * vector.z;
  return result;
}

// スカラーと4x4行列の積
Matrix4x4 Multiply(float scalar, const Matrix4x4 &matrix) {
  Matrix4x4 result = {};
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      result.m[i][j] = scalar * matrix.m[i][j];
    }
  }
  return result;
}

// 変換

// 座標変換
Vector3 TransformPoint(const Vector3 &vector, const Matrix4x4 &matrix) {
  Vector3 result =
      {}; // w=1がデカルト座標系であるので(x,y,z,1)のベクトルとしてmatrixとの積を取る
  result.x = vector.x * matrix.m[0][0] + vector.y * matrix.m[1][0] +
             vector.z * matrix.m[2][0] + 1.0f * matrix.m[3][0];
  result.y = vector.x * matrix.m[0][1] + vector.y * matrix.m[1][1] +
             vector.z * matrix.m[2][1] + 1.0f * matrix.m[3][1];
  result.z = vector.x * matrix.m[0][2] + vector.y * matrix.m[1][2] +
             vector.z * matrix.m[2][2] + 1.0f * matrix.m[3][2];
  float w = vector.x * matrix.m[0][3] + vector.y * matrix.m[1][3] +
            vector.z * matrix.m[2][3] + 1.0f * matrix.m[3][3];
  assert(
      w !=
      0.0f); // ベクトルに対して基本的な操作を行う行列でwが０になることはありえない
  result.x /=
      w; // w=1がデカルト座標系であるので、w除算することで同次座標をデカルト座標に戻す
  result.y /= w;
  result.z /= w;
  return result;
}

// ベクトル変換
Vector3 TransformVector(const Vector3 &vector, const Matrix4x4 &matrix) {
  Vector3 result = {};
  result.x = vector.x * matrix.m[0][0] + vector.y * matrix.m[1][0] +
             vector.z * matrix.m[2][0];
  result.y = vector.x * matrix.m[0][1] + vector.y * matrix.m[1][1] +
             vector.z * matrix.m[2][1];
  result.z = vector.x * matrix.m[0][2] + vector.y * matrix.m[1][2] +
             vector.z * matrix.m[2][2];
  return result;
}

// 球面をデカルト座標に変換
Vector3 SphericalToCartesian(float radius, float lat, float lon) {
  float x = radius * cosf(lat) * cosf(lon);
  float y = radius * sinf(lat);
  float z = radius * cosf(lat) * sinf(lon);
  return {x, y, z};
}

} // namespace MathUtils
} // namespace AreneMikanEngine