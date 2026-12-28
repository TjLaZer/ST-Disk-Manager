// Built-in program cruncher - by TjLaZer 2026
#pragma once
#include "disk.h"
bool canCrunch(const Bytes& prg, std::string& why);     // an ordinary program that is not packed yet
Bytes crunchProgram(const Bytes& prg);                  // checked by unpacking it again; throws Err if it cannot be done
bool isCrunched(const Bytes& f);
Bytes uncrunchProgram(const Bytes& f);
