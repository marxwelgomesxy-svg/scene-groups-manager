#pragma once

#include <string>
#include <vector>

namespace osgm {

struct SceneGroup {
	std::string id;
	std::string name;
	bool active = false;
	bool expanded = true;
	std::vector<std::string> scene_ids;
};

struct SceneRegistryEntry {
	std::string id;
	std::string last_known_name;
};

} // namespace osgm
