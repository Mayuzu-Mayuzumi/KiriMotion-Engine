// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Test-only host. A caller supplies generated unprotected members, never a path.
using FixtureReader = std::function<std::vector<uint8_t>(const std::u16string&)>;
void runStartupVM(const FixtureReader& read);

namespace TJS { class tTJS; }
using StorageExecutor = std::function<void(TJS::tTJS*, const std::u16string&)>;
void runStorageVM(const StorageExecutor& execute);
