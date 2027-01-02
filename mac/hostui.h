// Makes the windows of ../src/hostui.h - by TjLaZer 2026
#pragma once
#include "ui.h"
#include "../src/hostui.h"
typedef std::vector<uint32_t> Px32;
std::unique_ptr<Ui> macUi(const std::string& title, int w, int h);
