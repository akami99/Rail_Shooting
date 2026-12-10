#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace AreneMikanEngine {

/// <summary>
/// Undo / Redo 可能な汎用コマンドインターフェース
/// </summary>
class IUndoableCommand {
public:
    virtual ~IUndoableCommand() = default;
    virtual void Execute() = 0;
    virtual void Undo() = 0;
    virtual const char* GetLabel() const = 0;
};

/// <summary>
/// 設定構造体などの変更前・変更後スナップショットを保持する汎用コマンド
/// </summary>
template <typename T>
class SnapshotCommand final : public IUndoableCommand {
public:
    using ApplyFn = std::function<void(const T&)>;

    SnapshotCommand(T before, T after, ApplyFn applyFn, std::string label)
        : before_(std::move(before)),
          after_(std::move(after)),
          applyFn_(std::move(applyFn)),
          label_(std::move(label)) {}

    void Execute() override {
        if (applyFn_) {
            applyFn_(after_);
        }
    }

    void Undo() override {
        if (applyFn_) {
            applyFn_(before_);
        }
    }

    const char* GetLabel() const override { return label_.c_str(); }

private:
    T before_;
    T after_;
    ApplyFn applyFn_;
    std::string label_;
};

/// <summary>
/// 汎用 Undo / Redo 履歴管理クラス
/// </summary>
class CommandHistory {
public:
    static constexpr size_t kDefaultMaxHistory = 64;

    explicit CommandHistory(size_t maxHistory = kDefaultMaxHistory)
        : maxHistory_(maxHistory) {}

    /// <summary>コマンドを実行して Undo スタックへ積む</summary>
    void ExecuteAndPush(std::unique_ptr<IUndoableCommand> command) {
        if (!command) return;
        command->Execute();
        RecordExecuted(std::move(command));
    }

    /// <summary>すでに反映済みの変更を Undo スタックへ積む</summary>
    void RecordExecuted(std::unique_ptr<IUndoableCommand> command) {
        if (!command) return;
        undoStack_.push_back(std::move(command));
        if (undoStack_.size() > maxHistory_) {
            undoStack_.pop_front();
        }
        redoStack_.clear();
        ++currentVersion_;
    }

    bool Undo() {
        if (undoStack_.empty()) return false;
        auto cmd = std::move(undoStack_.back());
        undoStack_.pop_back();
        cmd->Undo();
        redoStack_.push_back(std::move(cmd));
        --currentVersion_;
        return true;
    }

    bool Redo() {
        if (redoStack_.empty()) return false;
        auto cmd = std::move(redoStack_.back());
        redoStack_.pop_back();
        cmd->Execute();
        undoStack_.push_back(std::move(cmd));
        ++currentVersion_;
        return true;
    }

    bool CanUndo() const { return !undoStack_.empty(); }
    bool CanRedo() const { return !redoStack_.empty(); }
    size_t GetUndoCount() const { return undoStack_.size(); }
    size_t GetRedoCount() const { return redoStack_.size(); }

    const char* GetUndoLabel() const {
        return undoStack_.empty() ? "" : undoStack_.back()->GetLabel();
    }

    const char* GetRedoLabel() const {
        return redoStack_.empty() ? "" : redoStack_.back()->GetLabel();
    }

    void Clear() {
        undoStack_.clear();
        redoStack_.clear();
        currentVersion_ = 0;
        savedVersion_ = 0;
    }

    void MarkSaved() { savedVersion_ = currentVersion_; }
    bool IsDirty() const { return currentVersion_ != savedVersion_; }

private:
    size_t maxHistory_ = kDefaultMaxHistory;
    std::deque<std::unique_ptr<IUndoableCommand>> undoStack_;
    std::deque<std::unique_ptr<IUndoableCommand>> redoStack_;
    int64_t currentVersion_ = 0;
    int64_t savedVersion_ = 0;
};

} // namespace AreneMikanEngine
