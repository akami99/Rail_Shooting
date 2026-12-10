#pragma once

#include "Config/CommandHistory.h"
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>

#ifdef USE_IMGUI
#include "imgui.h"

namespace AreneMikanEngine {
namespace ImGuiConfig {

/// <summary>
/// ImGui の連続ドラッグ/スライダー編集を「編集開始〜確定」で1コマンドにまとめるセッション管理
/// </summary>
template <typename T>
class EditSession {
public:
    void BeginFrame(const T& currentSnapshot) {
        preFrameSnapshot_ = currentSnapshot;
    }

    void EndFrame(const T& currentSnapshot,
                  bool anyEditedThisFrame,
                  CommandHistory& history,
                  const std::function<void(const T&)>& applyFn,
                  const char* label = "Edit Config") {
        if (!isEditing_ && (anyEditedThisFrame || ImGui::IsAnyItemActive())) {
            editStartSnapshot_ = preFrameSnapshot_;
            isEditing_ = true;
            hasPendingChange_ = anyEditedThisFrame;
        } else if (isEditing_ && anyEditedThisFrame) {
            hasPendingChange_ = true;
        }

        if (isEditing_ && !ImGui::IsAnyItemActive()) {
            bool changed = hasPendingChange_;
            if constexpr (std::is_trivially_copyable_v<T>) {
                changed = changed && (std::memcmp(&currentSnapshot, &editStartSnapshot_, sizeof(T)) != 0);
            }
            if (changed) {
                history.RecordExecuted(std::make_unique<SnapshotCommand<T>>(
                    editStartSnapshot_, currentSnapshot, applyFn, label));
            }
            isEditing_ = false;
            hasPendingChange_ = false;
        }
    }

private:
    bool isEditing_ = false;
    bool hasPendingChange_ = false;
    T preFrameSnapshot_{};
    T editStartSnapshot_{};
};

/// <summary>
/// 共通の Undo / Redo / Save / Reload ツールバーを描画する
/// </summary>
inline void DrawConfigToolbar(const char* id,
                              CommandHistory& history,
                              const std::function<bool()>& onSave,
                              const std::function<bool()>& onReload) {
    ImGui::PushID(id);

    ImGui::BeginDisabled(!history.CanUndo());
    if (ImGui::Button("Undo")) {
        history.Undo();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && history.CanUndo()) {
        ImGui::SetTooltip("Undo: %s", history.GetUndoLabel());
    }
    ImGui::EndDisabled();

    ImGui::SameLine();
    ImGui::BeginDisabled(!history.CanRedo());
    if (ImGui::Button("Redo")) {
        history.Redo();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && history.CanRedo()) {
        ImGui::SetTooltip("Redo: %s", history.GetRedoLabel());
    }
    ImGui::EndDisabled();

    ImGui::SameLine();
    const char* saveLabel = history.IsDirty() ? "Save*" : "Save";
    if (ImGui::Button(saveLabel)) {
        if (onSave && onSave()) {
            history.MarkSaved();
        }
    }

    ImGui::SameLine();
    if (ImGui::Button("Reload")) {
        if (onReload) {
            onReload();
        }
    }

    ImGui::SameLine();
    ImGui::TextDisabled("(%zu / %zu)", history.GetUndoCount(), history.GetRedoCount());

    ImGui::PopID();
}

} // namespace ImGuiConfig
} // namespace AreneMikanEngine

#endif // USE_IMGUI
