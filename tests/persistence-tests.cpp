#include "test-harness.hpp"

#include "persistence.hpp"
#include "scene-groups-manager.hpp"

#include <filesystem>
#include <fstream>

using namespace osgm;
namespace fs = std::filesystem;

namespace {

std::string TempConfigPath(const std::string &suffix)
{
	fs::path p = fs::temp_directory_path() /
		     ("osgm_test_" + suffix + ".json");
	std::error_code ec;
	fs::remove(p, ec);
	fs::remove(fs::path(p.string() + ".bak"), ec);
	fs::remove(fs::path(p.string() + ".tmp"), ec);
	return p.string();
}

void CleanupFiles(const std::string &base)
{
	std::error_code ec;
	fs::path dir = fs::path(base).parent_path();
	std::string stem = fs::path(base).filename().string();
	for (const auto &entry : fs::directory_iterator(dir, ec)) {
		if (entry.path().filename().string().find(stem) == 0) {
			fs::remove(entry.path(), ec);
		}
	}
}

} // namespace

OSGM_TEST(Test18_19_PersistenceRestartAndCollectionIsolation)
{
	const std::string cfg = TempConfigPath("isolation");
	PersistenceStore store(cfg);

	// Save two separate scene collections
	PluginConfigDocument doc;
	doc.settings.auto_consume_on_program_exit = true;
	doc.settings.confirm_before_restore = false;

	SceneGroupsManager col_a;
	auto ga = col_a.CreateGroup("CÂMERAS", true);
	col_a.AddScenesToGroup(ga.group_id, {"id-a1", "id-a2"});
	col_a.MarkSceneConsumed("id-a2");
	col_a.OnSceneRenamed("id-a2", "Câmera 02");
	auto export_a = col_a.ExportCollection();
	export_a.collection_name = "Culto Domingo";
	doc.collections["Culto Domingo"] = export_a;

	SceneGroupsManager col_b;
	auto gb = col_b.CreateGroup("PODCAST", false);
	col_b.AddSceneToGroup(gb.group_id, "id-b1", "Host");
	auto export_b = col_b.ExportCollection();
	export_b.collection_name = "Studio Podcast";
	doc.collections["Studio Podcast"] = export_b;

	auto save_res = store.Save(doc);
	OSGM_EXPECT_TRUE(save_res.ok);

	// Simulate OBS restart -> load fresh instance
	auto load_res = store.Load();
	OSGM_EXPECT_TRUE(load_res.ok);
	OSGM_EXPECT_FALSE(load_res.recovered_from_backup);
	OSGM_EXPECT_FALSE(load_res.document.settings.confirm_before_restore);
	OSGM_EXPECT_EQ(load_res.document.collections.size(), size_t(2));

	SceneGroupsManager reloaded_a;
	reloaded_a.LoadCollection(
		load_res.document.collections.at("Culto Domingo"));
	OSGM_EXPECT_EQ(reloaded_a.groups().size(), size_t(1));
	OSGM_EXPECT_EQ(reloaded_a.groups()[0].name, std::string("CÂMERAS"));
	OSGM_EXPECT_TRUE(reloaded_a.groups()[0].active);
	OSGM_EXPECT_TRUE(reloaded_a.IsSceneConsumed("id-a2"));
	OSGM_EXPECT_FALSE(reloaded_a.IsSceneConsumed("id-b1"));

	SceneGroupsManager reloaded_b;
	reloaded_b.LoadCollection(
		load_res.document.collections.at("Studio Podcast"));
	OSGM_EXPECT_EQ(reloaded_b.groups().size(), size_t(1));
	OSGM_EXPECT_EQ(reloaded_b.groups()[0].name, std::string("PODCAST"));
	OSGM_EXPECT_FALSE(reloaded_b.groups()[0].active);

	CleanupFiles(cfg);
}

OSGM_TEST(Test24_InvalidConfigIsPreservedAndDetected)
{
	const std::string cfg = TempConfigPath("invalid");
	{
		std::ofstream ofs(cfg, std::ios::binary);
		ofs << "{ broken json !!! ";
	}

	PersistenceStore store(cfg);
	auto load_res = store.Load();
	OSGM_EXPECT_FALSE(load_res.ok);
	OSGM_EXPECT_TRUE(load_res.corrupt_file_preserved);
	OSGM_EXPECT_TRUE(fs::exists(load_res.corrupt_backup_path));

	CleanupFiles(cfg);
}

OSGM_TEST(Test25_RecoverFromBackupWhenMainCorrupted)
{
	const std::string cfg = TempConfigPath("recover");
	PersistenceStore store(cfg);

	// First valid save
	PluginConfigDocument doc1;
	SceneGroupsManager mgr;
	auto g = mgr.CreateGroup("ORQUESTRA", true);
	mgr.AddSceneToGroup(g.group_id, "id-m1", "Maestro");
	auto col1 = mgr.ExportCollection();
	col1.collection_name = "Default";
	doc1.collections["Default"] = col1;
	OSGM_EXPECT_TRUE(store.Save(doc1).ok);

	// Second valid save -> creates .bak containing first valid save
	doc1.settings.confirm_before_restore = false;
	OSGM_EXPECT_TRUE(store.Save(doc1).ok);
	OSGM_EXPECT_TRUE(fs::exists(store.backup_path()));

	// Corrupt primary config.json
	{
		std::ofstream ofs(cfg, std::ios::binary | std::ios::trunc);
		ofs << "NOT_JSON_AT_ALL";
	}

	auto load_res = store.Load();
	OSGM_EXPECT_TRUE(load_res.ok);
	OSGM_EXPECT_TRUE(load_res.recovered_from_backup);
	OSGM_EXPECT_TRUE(load_res.corrupt_file_preserved);
	OSGM_EXPECT_TRUE(fs::exists(load_res.corrupt_backup_path));
	OSGM_EXPECT_EQ(
		load_res.document.collections.at("Default").groups[0].name,
		std::string("ORQUESTRA"));

	CleanupFiles(cfg);
}
