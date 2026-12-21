// Internal flash (LittleFS) and microSD, with safe behaviour when either is missing or damaged.
#pragma once
#include <Arduino.h>
#include <FS.h>

namespace storage {

void begin();                  // never blocks for long and never formats a partition that holds data
bool flashOk();
bool sdOk();
bool retrySd();                // user pressed "retry": try mounting the card again
const char *flashStatus();     // human-readable mount result
bool formatFlash();            // ONLY on explicit user request: erases everything on internal flash storage

FS *notesFs();                 // microSD when present, otherwise internal flash, otherwise nullptr
const char *notesLabel();      // "microSD" / "internal flash" / "none"
bool notesOnSd();

uint64_t flashTotal();
uint64_t flashUsed();
uint64_t sdTotal();
uint64_t sdUsed();
const char *sdTypeName();

// Whole-file helpers used for notes. Writes are atomic (temp file, verify, rename) so a pulled card never leaves a half note.
bool writeFile(FS &fs, const String &path, const String &data, String &err);
bool readFile(FS &fs, const String &path, String &out, size_t maxBytes = 8192);
bool ensureDir(FS &fs, const String &path);

}  // namespace storage
