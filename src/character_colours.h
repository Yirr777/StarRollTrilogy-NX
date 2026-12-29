#pragma once
#include <cstdint>
#include <span>

// The characters' colours from the coin bank (src/bank.cpp keeps which are bought and the ones put on, mp3-patches/records.c
// sells them): 0 to COMBINED_CHARACTER_COLOURS - 1 in the bank's order, -1 a character's own. Yoshi's are src/yoshi.h's.
constexpr int COMBINED_CHARACTER_COLOURS = 5;

// `file`, a file of one of the three games as it is unpacked, with each of MP3's eight characters in their colour of
// `colours`, of the same size and layout; false, and nothing changed, if there is nothing to change in it.
bool combined_character_recolour(std::span<uint8_t> file, const int (&colours)[8]);
