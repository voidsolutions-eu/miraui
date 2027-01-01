#pragma once
#include<iostream>

// debug builds check for mistakes and log them. every compiler defines NDEBUG for release builds, only visual studio has _DEBUG
#ifndef NDEBUG
#define MIRAUI_DEBUG
#endif

namespace mira::debug {
	void log(std::string str);
}
