// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/project.hpp"

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace vier {

class Command {
public:
    virtual ~Command() = default;
    virtual void execute() = 0;
    virtual void undo() = 0;
    virtual std::string name() const = 0;
};

// Generic do/undo command (used for property edits, track toggles, etc.).
class LambdaCommand : public Command {
public:
    LambdaCommand(std::string name, std::function<void()> doFn, std::function<void()> undoFn)
        : name_(std::move(name)), doFn_(std::move(doFn)), undoFn_(std::move(undoFn)) {}
    void execute() override { if (doFn_) doFn_(); }
    void undo() override { if (undoFn_) undoFn_(); }
    std::string name() const override { return name_; }
private:
    std::string name_;
    std::function<void()> doFn_, undoFn_;
};

// Sequence snapshot command: captures before/after of one sequence. This is
// deliberately simple and correct for every timeline operation (trim/move/
// split/ripple all mutate one sequence). Memory cost is O(sequence) per edit.
class SequenceSnapshotCommand : public Command {
public:
    SequenceSnapshotCommand(Project& project, std::string sequenceId, std::string name,
                            Sequence before, Sequence after)
        : project_(project), sequenceId_(std::move(sequenceId)), name_(std::move(name)),
          before_(std::move(before)), after_(std::move(after)) {}
    void execute() override { assign(after_); }
    void undo() override { assign(before_); }
    std::string name() const override { return name_; }
private:
    void assign(const Sequence& snapshot) {
        if (Sequence* s = project_.findSequence(sequenceId_)) *s = snapshot;
    }
    Project& project_;
    std::string sequenceId_;
    std::string name_;
    Sequence before_;
    Sequence after_;
};

using CommandPtr = std::unique_ptr<Command>;

class History {
public:
    explicit History(std::size_t limit = 10000) : limit_(limit) {}
    // Executes and records a command.
    void execute(CommandPtr cmd) {
        if (!cmd) return;
        cmd->execute();
        pushExecuted(std::move(cmd));
    }
    // Records a command whose execute() has already been applied by the caller.
    void pushExecuted(CommandPtr cmd) {
        if (!cmd) return;
        undoStack_.push_back(std::move(cmd));
        while (undoStack_.size() > limit_) undoStack_.pop_front();
        redoStack_.clear();
    }
    bool undo() {
        if (undoStack_.empty()) return false;
        CommandPtr cmd = std::move(undoStack_.back());
        undoStack_.pop_back();
        cmd->undo();
        redoName_ = cmd->name();
        redoStack_.push_back(std::move(cmd));
        return true;
    }
    bool redo() {
        if (redoStack_.empty()) return false;
        CommandPtr cmd = std::move(redoStack_.back());
        redoStack_.pop_back();
        cmd->execute();
        undoStack_.push_back(std::move(cmd));
        return true;
    }
    bool canUndo() const { return !undoStack_.empty(); }
    bool canRedo() const { return !redoStack_.empty(); }
    std::string undoName() const { return undoStack_.empty() ? std::string{} : undoStack_.back()->name(); }
    std::string redoName() const { return redoStack_.empty() ? std::string{} : redoStack_.back()->name(); }
    void clear() { undoStack_.clear(); redoStack_.clear(); }
    std::size_t size() const { return undoStack_.size(); }
private:
    std::size_t limit_;
    std::deque<CommandPtr> undoStack_;
    std::vector<CommandPtr> redoStack_;
    std::string redoName_;
};

} // namespace vier
