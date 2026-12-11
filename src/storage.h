#pragma once
#include "save_codec.h"

// Beats and settings in flash: Preferences namespace "hyperflux", key "save", one byte blob.
SaveData storageLoad();  // defaults when nothing is saved or the blob is bad / an older format
void storageSave(const SaveData& d);
