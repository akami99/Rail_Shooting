#pragma once
#include "AbstractSceneFactory.h"

namespace AreneMikanEngine {

class SceneFactory : public AbstractSceneFactory {
public:
    // シーン生成メソッドの実装
    std::unique_ptr<BaseScene> CreateScene(const std::string& sceneName) override;
};

} // namespace AreneMikanEngine
