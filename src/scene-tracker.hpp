#pragma once

#include <string>

namespace osgm {

struct TrackerEventResult {
	bool program_changed = false;
	bool transition_aborted = false;
	std::string previous_program_scene_id;
	std::string current_program_scene_id;
	std::string scene_to_consume_id;
};

// Pure state machine that tracks Program vs Preview across Studio Mode ON/OFF,
// started/completed/aborted transitions, startup, collection switches and exit.
class SceneTracker {
public:
	SceneTracker() = default;

	// Called once after OBS finishes loading (or after collection switch).
	// Records baseline Program and Preview scenes WITHOUT consuming anything.
	void InitializeBaseline(const std::string &program_scene_id,
				const std::string &preview_scene_id,
				bool studio_mode_active);

	// Called when OBS begins switching collections or shutting down.
	// Suppresses all automatic consumption until a new baseline is set.
	void Suspend();

	void SetStudioMode(bool active);
	void OnPreviewChanged(const std::string &preview_scene_id);
	void OnTransitionStarted(const std::string &from_program_scene_id);

	// Called when transition_stop / OBS_FRONTEND_EVENT_TRANSITION_STOPPED /
	// OBS_FRONTEND_EVENT_SCENE_CHANGED fires with the confirmed active
	// Program scene (verified against output channel 0).
	TrackerEventResult OnTransitionCompleted(
		const std::string &confirmed_program_scene_id,
		bool auto_consume_enabled = true);

	// Called if a scene currently tracked is manually deleted in OBS.
	void OnSceneRemoved(const std::string &scene_id);

	bool is_ready() const { return ready_; }
	bool is_studio_mode() const { return studio_mode_active_; }
	bool is_transition_in_progress() const
	{
		return transition_in_progress_;
	}
	const std::string &program_scene_id() const
	{
		return current_program_scene_id_;
	}
	const std::string &preview_scene_id() const
	{
		return current_preview_scene_id_;
	}
	const std::string &pending_from_scene_id() const
	{
		return pending_from_scene_id_;
	}

private:
	bool ready_ = false;
	bool studio_mode_active_ = false;
	bool transition_in_progress_ = false;
	std::string current_program_scene_id_;
	std::string current_preview_scene_id_;
	std::string pending_from_scene_id_;
};

} // namespace osgm
