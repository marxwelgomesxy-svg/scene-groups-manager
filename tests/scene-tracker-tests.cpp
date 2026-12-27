#include "test-harness.hpp"

#include "scene-tracker.hpp"

using namespace osgm;

OSGM_TEST(Test12_PreviewNeverConsumesScene)
{
	SceneTracker tr;
	tr.InitializeBaseline("scene-a", "scene-b", true);

	tr.OnPreviewChanged("scene-c");
	tr.OnPreviewChanged("scene-d");
	tr.OnPreviewChanged("scene-a");

	OSGM_EXPECT_EQ(tr.program_scene_id(), std::string("scene-a"));
	OSGM_EXPECT_EQ(tr.preview_scene_id(), std::string("scene-a"));
	OSGM_EXPECT_FALSE(tr.is_transition_in_progress());
}

OSGM_TEST(Test13_14_ProgramAndCompletedTransitionConsumesOnlyPrevious)
{
	SceneTracker tr;
	tr.InitializeBaseline("solista", "coral", false);

	tr.OnTransitionStarted("solista");
	OSGM_EXPECT_TRUE(tr.is_transition_in_progress());

	auto res = tr.OnTransitionCompleted("coral", true);
	OSGM_EXPECT_TRUE(res.program_changed);
	OSGM_EXPECT_FALSE(res.transition_aborted);
	OSGM_EXPECT_EQ(res.previous_program_scene_id, std::string("solista"));
	OSGM_EXPECT_EQ(res.current_program_scene_id, std::string("coral"));
	OSGM_EXPECT_EQ(res.scene_to_consume_id, std::string("solista"));
}

OSGM_TEST(Test15_InterruptedOrRevertedTransitionDoesNotConsume)
{
	SceneTracker tr;
	tr.InitializeBaseline("solista", "coral", true);

	// T-bar started moving from solista toward coral, then reverted!
	tr.OnTransitionStarted("solista");
	auto res = tr.OnTransitionCompleted("solista", true);

	OSGM_EXPECT_FALSE(res.program_changed);
	OSGM_EXPECT_TRUE(res.transition_aborted);
	OSGM_EXPECT_EQ(res.scene_to_consume_id, std::string(""));
	OSGM_EXPECT_EQ(tr.program_scene_id(), std::string("solista"));
}

OSGM_TEST(Test16_StudioModeEnabled)
{
	SceneTracker tr;
	tr.InitializeBaseline("cam1", "", false);
	tr.SetStudioMode(true);
	tr.OnPreviewChanged("cam2");

	// Selecting cam2 on Preview does not affect Program
	OSGM_EXPECT_EQ(tr.program_scene_id(), std::string("cam1"));
	OSGM_EXPECT_EQ(tr.preview_scene_id(), std::string("cam2"));

	// Completing transition from cam1 to cam2 consumes cam1 only
	tr.OnTransitionStarted("cam1");
	auto res = tr.OnTransitionCompleted("cam2", true);
	OSGM_EXPECT_EQ(res.scene_to_consume_id, std::string("cam1"));
	OSGM_EXPECT_EQ(tr.program_scene_id(), std::string("cam2"));
}

OSGM_TEST(Test17_StudioModeDisabled)
{
	SceneTracker tr;
	tr.InitializeBaseline("cam1", "cam2", true);
	tr.SetStudioMode(false);
	OSGM_EXPECT_EQ(tr.preview_scene_id(), std::string(""));

	// Direct cut/transition in non-Studio Mode
	tr.OnTransitionStarted("cam1");
	auto res = tr.OnTransitionCompleted("cam3", true);
	OSGM_EXPECT_EQ(res.scene_to_consume_id, std::string("cam1"));
	OSGM_EXPECT_EQ(tr.program_scene_id(), std::string("cam3"));
}

OSGM_TEST(Test18_StartupAndShutdownNeverConsumeProgramScene)
{
	SceneTracker tr;
	// Before baseline initialization, transition callbacks do nothing
	auto before = tr.OnTransitionCompleted("cam1", true);
	OSGM_EXPECT_FALSE(before.program_changed);
	OSGM_EXPECT_EQ(before.scene_to_consume_id, std::string(""));

	// Baseline records initial Program without consuming it
	tr.InitializeBaseline("cam1", "cam2", true);
	OSGM_EXPECT_EQ(tr.program_scene_id(), std::string("cam1"));

	// During exit/suspend, no consumption occurs
	tr.Suspend();
	auto during_exit = tr.OnTransitionCompleted("cam2", true);
	OSGM_EXPECT_FALSE(during_exit.program_changed);
	OSGM_EXPECT_EQ(during_exit.scene_to_consume_id, std::string(""));
}
