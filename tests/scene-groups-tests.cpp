#include "test-harness.hpp"

#include "scene-groups-manager.hpp"

using namespace osgm;

namespace {

std::vector<SceneDescriptor> SampleScenes()
{
	return {
		{"id-cam1", "Câmera 01", true},
		{"id-cam2", "Câmera 02", true},
		{"id-cam3", "Câmera 03", true},
		{"id-sol", "Solista", true},
		{"id-cor", "Coral", true},
		{"id-due", "Dueto", true},
	};
}

} // namespace

OSGM_TEST(Test01_CreateGroup)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());

	auto res = mgr.CreateGroup("CÂMERAS");
	OSGM_EXPECT_TRUE(res.ok);
	OSGM_EXPECT_EQ(mgr.groups().size(), size_t(1));
	OSGM_EXPECT_EQ(mgr.groups()[0].name, std::string("CÂMERAS"));
	OSGM_EXPECT_FALSE(mgr.groups()[0].active);

	auto dup_exact = mgr.CreateGroup("CÂMERAS");
	OSGM_EXPECT_FALSE(dup_exact.ok);

	auto dup_trim = mgr.CreateGroup("  CÂMERAS  ");
	OSGM_EXPECT_FALSE(dup_trim.ok);

	auto empty = mgr.CreateGroup("   ");
	OSGM_EXPECT_FALSE(empty.ok);
}

OSGM_TEST(Test02_RenameGroup)
{
	SceneGroupsManager mgr;
	auto g = mgr.CreateGroup("LOUVOR");
	OSGM_EXPECT_TRUE(g.ok);

	auto r = mgr.RenameGroup(g.group_id, "MINISTÉRIO DE LOUVOR");
	OSGM_EXPECT_TRUE(r.ok);
	OSGM_EXPECT_EQ(mgr.FindGroup(g.group_id)->name,
		       std::string("MINISTÉRIO DE LOUVOR"));

	auto bad = mgr.RenameGroup(g.group_id, "  ");
	OSGM_EXPECT_FALSE(bad.ok);
}

OSGM_TEST(Test03_DeleteGroupPreservesScenes)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());

	auto g = mgr.CreateGroup("APOIO");
	mgr.AddSceneToGroup(g.group_id, "id-cam1");
	OSGM_EXPECT_TRUE(mgr.IsSceneManaged("id-cam1"));

	OSGM_EXPECT_TRUE(mgr.DeleteGroup(g.group_id));
	OSGM_EXPECT_EQ(mgr.groups().size(), size_t(0));
	// Scene still exists untouched in OBS scene list!
	OSGM_EXPECT_TRUE(mgr.SceneExists("id-cam1"));
	OSGM_EXPECT_FALSE(mgr.IsSceneManaged("id-cam1"));
}

OSGM_TEST(Test04_AddSingleAndMultipleScenes)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g = mgr.CreateGroup("CÂMERAS");

	OSGM_EXPECT_TRUE(mgr.AddSceneToGroup(g.group_id, "id-cam1"));
	OSGM_EXPECT_FALSE(mgr.AddSceneToGroup(g.group_id, "id-cam1")); // no dup
	int added = mgr.AddScenesToGroup(
		g.group_id, {"id-cam1", "id-cam2", "id-cam3"});
	OSGM_EXPECT_EQ(added, 2);
	OSGM_EXPECT_EQ(mgr.FindGroup(g.group_id)->scene_ids.size(), size_t(3));
}

OSGM_TEST(Test05_RemoveSingleAndMultipleScenes)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g = mgr.CreateGroup("LOUVOR");
	mgr.AddScenesToGroup(g.group_id, {"id-sol", "id-cor", "id-due"});

	OSGM_EXPECT_TRUE(mgr.RemoveSceneFromGroup(g.group_id, "id-sol"));
	OSGM_EXPECT_FALSE(mgr.RemoveSceneFromGroup(g.group_id, "id-sol"));
	int removed = mgr.RemoveScenesFromGroup(
		g.group_id, {"id-cor", "id-due", "id-sol"});
	OSGM_EXPECT_EQ(removed, 2);
	OSGM_EXPECT_EQ(mgr.FindGroup(g.group_id)->scene_ids.size(), size_t(0));
}

OSGM_TEST(Test06_07_ActivateAndDeactivateGroup)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g = mgr.CreateGroup("CÂMERAS", false);
	mgr.AddScenesToGroup(g.group_id, {"id-cam1", "id-cam2"});

	bool managed = false;
	OSGM_EXPECT_FALSE(mgr.ComputeEffectiveVisibility("id-cam1", managed));
	OSGM_EXPECT_TRUE(managed);

	OSGM_EXPECT_TRUE(mgr.SetGroupActive(g.group_id, true));
	OSGM_EXPECT_TRUE(mgr.ComputeEffectiveVisibility("id-cam1", managed));
	OSGM_EXPECT_TRUE(mgr.ComputeEffectiveVisibility("id-cam2", managed));

	OSGM_EXPECT_TRUE(mgr.SetGroupActive(g.group_id, false));
	OSGM_EXPECT_FALSE(mgr.ComputeEffectiveVisibility("id-cam1", managed));
}

OSGM_TEST(Test08_SceneInTwoGroups)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g_cam = mgr.CreateGroup("CÂMERAS", true);
	auto g_culto = mgr.CreateGroup("CULTO", true);

	mgr.AddSceneToGroup(g_cam.group_id, "id-cam1");
	mgr.AddSceneToGroup(g_culto.group_id, "id-cam1");

	bool managed = false;
	mgr.SetGroupActive(g_cam.group_id, false);
	// Still active in CULTO -> remains visible!
	OSGM_EXPECT_TRUE(mgr.ComputeEffectiveVisibility("id-cam1", managed));
	OSGM_EXPECT_TRUE(managed);

	mgr.SetGroupActive(g_culto.group_id, false);
	// No active group left -> now unavailable!
	OSGM_EXPECT_FALSE(mgr.ComputeEffectiveVisibility("id-cam1", managed));
}

OSGM_TEST(Test09_10_ConsumedSceneAndGroupReactivation)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g1 = mgr.CreateGroup("LOUVOR", true);
	auto g2 = mgr.CreateGroup("ESPECIAL", true);
	mgr.AddSceneToGroup(g1.group_id, "id-sol");
	mgr.AddSceneToGroup(g2.group_id, "id-sol");

	OSGM_EXPECT_TRUE(mgr.MarkSceneConsumed("id-sol", true));
	OSGM_EXPECT_TRUE(mgr.IsSceneConsumed("id-sol"));

	// Consumption overrides BOTH active groups!
	bool managed = false;
	OSGM_EXPECT_FALSE(mgr.ComputeEffectiveVisibility("id-sol", managed));

	// Deactivating and reactivating groups MUST NOT restore consumed scenes.
	mgr.SetGroupActive(g1.group_id, false);
	mgr.SetGroupActive(g1.group_id, true);
	OSGM_EXPECT_TRUE(mgr.IsSceneConsumed("id-sol"));
	OSGM_EXPECT_FALSE(mgr.ComputeEffectiveVisibility("id-sol", managed));
}

OSGM_TEST(Test11_ManualRestorePreservesProgramAndPreview)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g = mgr.CreateGroup("LOUVOR", true);
	mgr.AddScenesToGroup(g.group_id, {"id-sol", "id-cor", "id-due"});
	mgr.MarkSceneConsumed("id-sol");
	mgr.MarkSceneConsumed("id-cor");
	mgr.SetProgramScene("id-due");
	mgr.SetPreviewScene("id-cam1");

	const size_t restored = mgr.RestoreAllConsumedScenes();
	OSGM_EXPECT_EQ(restored, size_t(2));
	OSGM_EXPECT_EQ(mgr.ConsumedCount(), size_t(0));
	OSGM_EXPECT_EQ(mgr.program_scene_id(), std::string("id-due"));
	OSGM_EXPECT_EQ(mgr.preview_scene_id(), std::string("id-cam1"));

	bool managed = false;
	OSGM_EXPECT_TRUE(mgr.ComputeEffectiveVisibility("id-sol", managed));
	OSGM_EXPECT_TRUE(mgr.ComputeEffectiveVisibility("id-cor", managed));
}

OSGM_TEST(Test20_SceneRenamePreservesLinksAndConsumption)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g = mgr.CreateGroup("CÂMERAS", true);
	mgr.AddSceneToGroup(g.group_id, "id-cam1");
	mgr.MarkSceneConsumed("id-cam1");

	mgr.OnSceneRenamed("id-cam1", "Câmera Principal HD");
	OSGM_EXPECT_EQ(mgr.ResolveSceneName("id-cam1"),
		       std::string("Câmera Principal HD"));
	OSGM_EXPECT_TRUE(mgr.IsSceneManaged("id-cam1"));
	OSGM_EXPECT_TRUE(mgr.IsSceneConsumed("id-cam1"));
}

OSGM_TEST(Test21_ManualSceneDeletionMarksMissingWithoutPurging)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g = mgr.CreateGroup("CÂMERAS", true);
	mgr.AddSceneToGroup(g.group_id, "id-cam2");
	mgr.MarkSceneConsumed("id-cam2");

	mgr.OnSceneRemoved("id-cam2");
	OSGM_EXPECT_FALSE(mgr.SceneExists("id-cam2"));
	// Record is preserved!
	OSGM_EXPECT_TRUE(mgr.IsSceneManaged("id-cam2"));
	OSGM_EXPECT_TRUE(mgr.IsSceneConsumed("id-cam2"));

	auto view = mgr.BuildSceneViewInfo("id-cam2");
	OSGM_EXPECT_EQ(static_cast<int>(view.availability),
		       static_cast<int>(SceneAvailability::Missing));
	OSGM_EXPECT_EQ(view.name, std::string("Câmera 02"));
}

OSGM_TEST(Test23_EmptyGroupBehavior)
{
	SceneGroupsManager mgr;
	mgr.SyncExistingScenes(SampleScenes());
	auto g = mgr.CreateGroup("VAZIO", true);
	OSGM_EXPECT_TRUE(g.ok);
	OSGM_EXPECT_EQ(mgr.BuildGroupSceneViews(g.group_id).size(), size_t(0));
	OSGM_EXPECT_EQ(mgr.BuildDesiredMultiviewStates().size(), size_t(0));
	OSGM_EXPECT_TRUE(mgr.SetGroupActive(g.group_id, false));
	OSGM_EXPECT_TRUE(mgr.SetGroupActive(g.group_id, true));
}
