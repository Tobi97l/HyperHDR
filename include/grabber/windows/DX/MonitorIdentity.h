// Copyright (c) 2026 awawa-dev
// SPDX-License-Identifier: MIT
#pragma once

#include <string>
#include <vector>
#include <windows.h>

namespace MonitorIdentity
{
	struct Monitor
	{
		LUID adapterId{};
		std::wstring sourceName;
		std::wstring stableId;
		std::wstring friendlyName;
	};

	// Empty identities are deliberately not replaced by a volatile GDI display name.
	std::vector<Monitor> enumerate();

	// A cloned source or a duplicate identity cannot identify one physical monitor.
	std::wstring deviceKey(const std::vector<Monitor>& monitors, const LUID& adapterId, const std::wstring& sourceName);
}
