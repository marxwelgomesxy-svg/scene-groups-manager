#pragma once

#include "models/plugin-settings.hpp"
#include "utils/simple-json.hpp"

#include <string>
#include <unordered_map>

namespace osgm {

struct PluginConfigDocument {
	int schema_version = 1;
	PluginSettings settings;
	std::unordered_map<std::string, CollectionData> collections;
};

struct LoadResult {
	bool ok = false;
	bool recovered_from_backup = false;
	bool file_was_missing = false;
	bool corrupt_file_preserved = false;
	std::string corrupt_backup_path;
	std::string warning_or_error;
	PluginConfigDocument document;
};

struct SaveResult {
	bool ok = false;
	std::string error;
};

class PersistenceStore {
public:
	explicit PersistenceStore(std::string config_file_path);

	const std::string &config_path() const { return config_path_; }
	std::string backup_path() const { return config_path_ + ".bak"; }
	std::string temp_path() const { return config_path_ + ".tmp"; }

	LoadResult Load() const;
	SaveResult Save(const PluginConfigDocument &doc) const;

	static JsonValue SerializeDocument(const PluginConfigDocument &doc);
	static bool DeserializeDocument(const JsonValue &root,
					PluginConfigDocument &out_doc,
					std::string &out_error);

private:
	static bool ReadTextFile(const std::string &path, std::string &out);
	static bool WriteFileAtomic(const std::string &target_path,
				    const std::string &backup_path,
				    const std::string &temp_path,
				    const std::string &content,
				    std::string &out_error);
	static bool PreserveCorruptFile(const std::string &src_path,
					std::string &out_preserved_path);
	static bool FileExists(const std::string &path);

	std::string config_path_;
};

} // namespace osgm
