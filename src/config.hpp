#pragma once

#include <string>

class Config {
private:
	std::string determinedPath;

public:
	bool load(const std::string& path);
	bool save();

	bool shuffle = false;
	bool oscilloscope = true;
	bool ripple = true;
};
