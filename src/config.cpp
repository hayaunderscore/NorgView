#include "thirdparty/mini/ini.h"
#include <config.hpp>
#include <raylib.h>
#include <string>
#include <strings.h>

static constexpr std::string SLASH = "/";

static bool getBool(const std::string& v)
{
	try {
		return std::stoi(v);
	} catch (std::exception const& e) {
		return (strncasecmp(v.c_str(), "true", v.size()) == 0);
	}
}

static const std::string toBool(bool& v)
{
	return v ? "true" : "false";
}

bool Config::load(const std::string& path)
{
	determinedPath = GetApplicationDirectory() + SLASH + path;
	if (!FileExists(determinedPath.c_str())) {
		return Config::save(); // Return prematurely, since we got nothing here
	}

	mINI::INIFile f(determinedPath);
	mINI::INIStructure ini;
	if (!f.read(ini))
		return false;

	shuffle = getBool(ini["general"]["shuffle"]);

	return true;
}

bool Config::save()
{
	mINI::INIFile f(determinedPath);
	mINI::INIStructure ini;

	ini["general"]["shuffle"] = toBool(shuffle);

	return f.write(ini);
}
