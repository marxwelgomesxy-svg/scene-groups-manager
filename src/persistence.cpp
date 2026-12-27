#include "persistence.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#define NOMINMAX
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace osgm {

namespace fs = std::filesystem;

namespace {

int ClampRefreshMode(int raw)
{
	if (raw < static_cast<int>(MultiviewRefreshMode::SafePrivateSettingsOnly) ||
	    raw > static_cast<int>(MultiviewRefreshMode::ManualNotifyOnly)) {
		return static_cast<int>(
			MultiviewRefreshMode::SafeQtWindowRefresh);
	}
	return raw;
}

bool FlushAndSyncFile(FILE *fp)
{
	if (!fp) {
		return false;
	}
	if (std::fflush(fp) != 0) {
		return false;
	}
#ifdef _WIN32
	int fd = _fileno(fp);
	if (fd >= 0 && _commit(fd) != 0) {
		return false;
	}
#else
	int fd = fileno(fp);
	if (fd >= 0 && fsync(fd) != 0) {
		return false;
	}
#endif
	return true;
}

bool AtomicReplaceFile(const std::string &src, const std::string &dst,
		       std::string &out_error)
{
#ifdef _WIN32
	std::wstring wsrc = fs::u8path(src).wstring();
	std::wstring wdst = fs::u8path(dst).wstring();
	if (!MoveFileExW(wsrc.c_str(), wdst.c_str(),
			 MOVEFILE_REPLACE_EXISTING |
				 MOVEFILE_WRITE_THROUGH)) {
		out_error = "MoveFileExW failed with error " +
			    std::to_string(GetLastError());
		return false;
	}
	return true;
#else
	std::error_code ec;
	fs::rename(fs::u8path(src), fs::u8path(dst), ec);
	if (ec) {
		out_error = "rename failed: " + ec.message();
		return false;
	}
	return true;
#endif
}

} // namespace

PersistenceStore::PersistenceStore(std::string config_file_path)
	: config_path_(std::move(config_file_path))
{
}

bool PersistenceStore::FileExists(const std::string &path)
{
	std::error_code ec;
	return fs::exists(fs::u8path(path), ec) &&
	       fs::is_regular_file(fs::u8path(path), ec);
}

bool PersistenceStore::ReadTextFile(const std::string &path, std::string &out)
{
	std::ifstream ifs(fs::u8path(path), std::ios::in | std::ios::binary);
	if (!ifs.is_open()) {
		return false;
	}
	std::ostringstream oss;
	oss << ifs.rdbuf();
	if (ifs.bad()) {
		return false;
	}
	out = oss.str();
	return true;
}

bool PersistenceStore::PreserveCorruptFile(const std::string &src_path,
					   std::string &out_preserved_path)
{
	const auto now = std::chrono::system_clock::now().time_since_epoch();
	const auto secs =
		std::chrono::duration_cast<std::chrono::seconds>(now).count();
	out_preserved_path = src_path + ".corrupt." + std::to_string(secs);

	std::error_code ec;
	fs::copy_file(fs::u8path(src_path), fs::u8path(out_preserved_path),
		      fs::copy_options::overwrite_existing, ec);
	return !ec;
}

bool PersistenceStore::WriteFileAtomic(const std::string &target_path,
				       const std::string &backup_path,
				       const std::string &temp_path,
				       const std::string &content,
				       std::string &out_error)
{
	std::error_code ec;
	fs::path parent = fs::u8path(target_path).parent_path();
	if (!parent.empty() && !fs::exists(parent, ec)) {
		fs::create_directories(parent, ec);
		if (ec) {
			out_error = "Não foi possível criar diretório: " +
				    ec.message();
			return false;
		}
	}

	FILE *fp = nullptr;
#ifdef _WIN32
	std::wstring wtmp = fs::u8path(temp_path).wstring();
	fp = _wfopen(wtmp.c_str(), L"wb");
#else
	fp = std::fopen(temp_path.c_str(), "wb");
#endif
	if (!fp) {
		out_error = "Não foi possível abrir arquivo temporário.";
		return false;
	}

	const size_t written =
		std::fwrite(content.data(), 1, content.size(), fp);
	const bool flushed = FlushAndSyncFile(fp);
	const int close_rc = std::fclose(fp);

	if (written != content.size() || !flushed || close_rc != 0) {
		fs::remove(fs::u8path(temp_path), ec);
		out_error = "Falha ao gravar ou sincronizar arquivo temporário.";
		return false;
	}

	// Preserve last known valid file as .bak before replacing
	if (FileExists(target_path)) {
		std::string existing_text;
		if (ReadTextFile(target_path, existing_text)) {
			JsonValue check_root;
			std::string parse_err;
			PluginConfigDocument check_doc;
			std::string schema_err;
			if (JsonValue::Parse(existing_text, check_root,
					     parse_err) &&
			    DeserializeDocument(check_root, check_doc,
						schema_err)) {
				fs::copy_file(
					fs::u8path(target_path),
					fs::u8path(backup_path),
					fs::copy_options::overwrite_existing,
					ec);
			}
		}
	}

	if (!AtomicReplaceFile(temp_path, target_path, out_error)) {
		fs::remove(fs::u8path(temp_path), ec);
		return false;
	}

	return true;
}

JsonValue PersistenceStore::SerializeDocument(const PluginConfigDocument &doc)
{
	JsonValue root = JsonValue::MakeObject();
	root.set("schema_version", JsonValue::MakeInt(doc.schema_version));

	JsonValue settings = JsonValue::MakeObject();
	settings.set("auto_consume_on_program_exit",
		     JsonValue::MakeBool(
			     doc.settings.auto_consume_on_program_exit));
	settings.set("consume_only_managed_scenes",
		     JsonValue::MakeBool(
			     doc.settings.consume_only_managed_scenes));
	settings.set("confirm_before_restore",
		     JsonValue::MakeBool(doc.settings.confirm_before_restore));
	settings.set("confirm_before_delete_group",
		     JsonValue::MakeBool(
			     doc.settings.confirm_before_delete_group));
	settings.set("hide_missing_scenes_by_default",
		     JsonValue::MakeBool(
			     doc.settings.hide_missing_scenes_by_default));
	settings.set("refresh_mode",
		     JsonValue::MakeInt(
			     static_cast<int64_t>(doc.settings.refresh_mode)));
	root.set("settings", std::move(settings));

	JsonValue collections = JsonValue::MakeObject();
	for (const auto &kv : doc.collections) {
		const CollectionData &col = kv.second;
		JsonValue cobj = JsonValue::MakeObject();
		cobj.set("collection_name",
			 JsonValue::MakeString(col.collection_name.empty()
						       ? kv.first
						       : col.collection_name));

		JsonValue groups_arr = JsonValue::MakeArray();
		for (const auto &g : col.groups) {
			JsonValue gobj = JsonValue::MakeObject();
			gobj.set("id", JsonValue::MakeString(g.id));
			gobj.set("name", JsonValue::MakeString(g.name));
			gobj.set("active", JsonValue::MakeBool(g.active));
			gobj.set("expanded", JsonValue::MakeBool(g.expanded));

			JsonValue sids = JsonValue::MakeArray();
			for (const auto &sid : g.scene_ids) {
				sids.push(JsonValue::MakeString(sid));
			}
			gobj.set("scene_ids", std::move(sids));
			groups_arr.push(std::move(gobj));
		}
		cobj.set("groups", std::move(groups_arr));

		JsonValue consumed_arr = JsonValue::MakeArray();
		for (const auto &sid : col.consumed_scene_ids) {
			consumed_arr.push(JsonValue::MakeString(sid));
		}
		cobj.set("consumed_scene_ids", std::move(consumed_arr));

		JsonValue known_arr = JsonValue::MakeArray();
		for (const auto &entry : col.known_scenes) {
			JsonValue eobj = JsonValue::MakeObject();
			eobj.set("id", JsonValue::MakeString(entry.id));
			eobj.set("last_known_name",
				 JsonValue::MakeString(entry.last_known_name));
			known_arr.push(std::move(eobj));
		}
		cobj.set("known_scenes", std::move(known_arr));

		collections.set(kv.first, std::move(cobj));
	}
	root.set("collections", std::move(collections));

	return root;
}

bool PersistenceStore::DeserializeDocument(const JsonValue &root,
					   PluginConfigDocument &out_doc,
					   std::string &out_error)
{
	if (!root.is_object()) {
		out_error = "Raiz do arquivo de configuração não é um objeto.";
		return false;
	}

	const JsonValue *ver = root.get("schema_version");
	if (!ver || !ver->is_number()) {
		out_error = "Campo obrigatório 'schema_version' ausente ou inválido.";
		return false;
	}
	const int schema_ver = static_cast<int>(ver->as_int(0));
	if (schema_ver < 1 || schema_ver > 1) {
		out_error = "Versão de esquema não suportada: " +
			    std::to_string(schema_ver);
		return false;
	}

	PluginConfigDocument doc;
	doc.schema_version = schema_ver;

	if (const JsonValue *settings = root.get("settings")) {
		if (!settings->is_object()) {
			out_error = "Campo 'settings' inválido.";
			return false;
		}
		if (const JsonValue *v =
			    settings->get("auto_consume_on_program_exit")) {
			doc.settings.auto_consume_on_program_exit =
				v->as_bool(true);
		}
		if (const JsonValue *v =
			    settings->get("consume_only_managed_scenes")) {
			doc.settings.consume_only_managed_scenes =
				v->as_bool(true);
		}
		if (const JsonValue *v =
			    settings->get("confirm_before_restore")) {
			doc.settings.confirm_before_restore = v->as_bool(true);
		}
		if (const JsonValue *v =
			    settings->get("confirm_before_delete_group")) {
			doc.settings.confirm_before_delete_group =
				v->as_bool(true);
		}
		if (const JsonValue *v =
			    settings->get("hide_missing_scenes_by_default")) {
			doc.settings.hide_missing_scenes_by_default =
				v->as_bool(false);
		}
		if (const JsonValue *v = settings->get("refresh_mode")) {
			doc.settings.refresh_mode =
				static_cast<MultiviewRefreshMode>(
					ClampRefreshMode(
						static_cast<int>(v->as_int(1))));
		}
	}

	if (const JsonValue *cols = root.get("collections")) {
		if (!cols->is_object()) {
			out_error = "Campo 'collections' inválido.";
			return false;
		}
		for (const auto &kv : cols->as_object()) {
			if (!kv.second.is_object()) {
				out_error = "Coleção '" + kv.first +
					    "' possui formato inválido.";
				return false;
			}
			CollectionData col;
			col.collection_name = kv.first;
			if (const JsonValue *cn =
				    kv.second.get("collection_name");
			    cn && cn->is_string()) {
				col.collection_name = cn->as_string();
			}

			if (const JsonValue *groups = kv.second.get("groups")) {
				if (!groups->is_array()) {
					out_error = "Lista 'groups' inválida.";
					return false;
				}
				for (const auto &gv : groups->as_array()) {
					if (!gv.is_object()) {
						out_error =
							"Grupo inválido na coleção '" +
							kv.first + "'.";
						return false;
					}
					SceneGroup g;
					if (const JsonValue *id = gv.get("id");
					    id && id->is_string()) {
						g.id = id->as_string();
					}
					if (const JsonValue *nm =
						    gv.get("name");
					    nm && nm->is_string()) {
						g.name = nm->as_string();
					}
					if (g.id.empty() || g.name.empty()) {
						out_error =
							"Grupo sem id ou nome válido.";
						return false;
					}
					if (const JsonValue *ac =
						    gv.get("active")) {
						g.active = ac->as_bool(false);
					}
					if (const JsonValue *ex =
						    gv.get("expanded")) {
						g.expanded = ex->as_bool(true);
					}
					if (const JsonValue *sids =
						    gv.get("scene_ids");
					    sids && sids->is_array()) {
						for (const auto &sv :
						     sids->as_array()) {
							if (sv.is_string() &&
							    !sv.as_string()
								     .empty()) {
								g.scene_ids
									.push_back(
										sv.as_string());
							}
						}
					}
					col.groups.push_back(std::move(g));
				}
			}

			if (const JsonValue *consumed =
				    kv.second.get("consumed_scene_ids");
			    consumed && consumed->is_array()) {
				for (const auto &sv : consumed->as_array()) {
					if (sv.is_string() &&
					    !sv.as_string().empty()) {
						col.consumed_scene_ids
							.push_back(
								sv.as_string());
					}
				}
			}

			if (const JsonValue *known =
				    kv.second.get("known_scenes");
			    known && known->is_array()) {
				for (const auto &ev : known->as_array()) {
					if (!ev.is_object()) {
						continue;
					}
					SceneRegistryEntry entry;
					if (const JsonValue *id = ev.get("id");
					    id && id->is_string()) {
						entry.id = id->as_string();
					}
					if (const JsonValue *nm =
						    ev.get("last_known_name");
					    nm && nm->is_string()) {
						entry.last_known_name =
							nm->as_string();
					}
					if (!entry.id.empty()) {
						col.known_scenes.push_back(
							std::move(entry));
					}
				}
			}

			doc.collections[kv.first] = std::move(col);
		}
	}

	out_doc = std::move(doc);
	return true;
}

LoadResult PersistenceStore::Load() const
{
	LoadResult res;

	if (!FileExists(config_path_)) {
		if (FileExists(backup_path())) {
			std::string bak_text;
			JsonValue bak_root;
			std::string parse_err, schema_err;
			if (ReadTextFile(backup_path(), bak_text) &&
			    JsonValue::Parse(bak_text, bak_root, parse_err) &&
			    DeserializeDocument(bak_root, res.document,
						schema_err)) {
				res.ok = true;
				res.recovered_from_backup = true;
				res.warning_or_error =
					"Arquivo principal ausente; configuração recuperada do backup.";
				return res;
			}
		}
		res.ok = true;
		res.file_was_missing = true;
		res.document = PluginConfigDocument{};
		return res;
	}

	std::string text;
	if (!ReadTextFile(config_path_, text)) {
		res.warning_or_error =
			"Falha ao ler arquivo de configuração principal.";
	} else {
		JsonValue root;
		std::string parse_err;
		std::string schema_err;
		if (JsonValue::Parse(text, root, parse_err) &&
		    DeserializeDocument(root, res.document, schema_err)) {
			res.ok = true;
			return res;
		}
		res.warning_or_error = !parse_err.empty() ? parse_err
							  : schema_err;
	}

	// Preserve corrupt file — NEVER delete user config silently!
	res.corrupt_file_preserved =
		PreserveCorruptFile(config_path_, res.corrupt_backup_path);

	// Attempt automatic recovery from .bak
	if (FileExists(backup_path())) {
		std::string bak_text;
		JsonValue bak_root;
		std::string parse_err, schema_err;
		if (ReadTextFile(backup_path(), bak_text) &&
		    JsonValue::Parse(bak_text, bak_root, parse_err) &&
		    DeserializeDocument(bak_root, res.document, schema_err)) {
			res.ok = true;
			res.recovered_from_backup = true;
			res.warning_or_error =
				"Configuração inválida preservada em backup. Dados restaurados da última cópia válida.";
			return res;
		}
	}

	res.ok = false;
	res.document = PluginConfigDocument{};
	return res;
}

SaveResult PersistenceStore::Save(const PluginConfigDocument &doc) const
{
	SaveResult res;
	const std::string json_text = SerializeDocument(doc).Dump(2);
	if (!WriteFileAtomic(config_path_, backup_path(), temp_path(),
			     json_text, res.error)) {
		return res;
	}
	res.ok = true;
	return res;
}

} // namespace osgm
