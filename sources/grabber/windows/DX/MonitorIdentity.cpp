// Copyright (c) 2026 awawa-dev
// SPDX-License-Identifier: MIT
#include <grabber/windows/DX/MonitorIdentity.h>

#include <algorithm>
#include <map>
#include <tuple>
#include <roapi.h>
#include <winrt/Windows.Devices.Display.Core.h>
#include <winrt/Windows.Foundation.Collections.h>

namespace
{
	bool sameAdapter(const LUID& left, const LUID& right)
	{
		return left.LowPart == right.LowPart && left.HighPart == right.HighPart;
	}

	// Qt may already have initialized this thread as an STA. Do not change its
	// apartment, and only balance successful RoInitialize calls.
	struct RuntimeApartment
	{
		HRESULT result = RoInitialize(RO_INIT_MULTITHREADED);
		~RuntimeApartment()
		{
			if (SUCCEEDED(result))
				RoUninitialize();
		}
	};

	using TargetKey = std::tuple<UINT32, INT32, UINT32>;
	struct TargetIdentity
	{
		std::wstring stableId;
		std::wstring devicePath;
	};
}

std::vector<MonitorIdentity::Monitor> MonitorIdentity::enumerate()
{
	RuntimeApartment apartment;
	if (FAILED(apartment.result) && apartment.result != RPC_E_CHANGED_MODE)
		return {};

	// AdapterRelativeId is the legacy DisplayConfig target ID. Adapter/target
	// numbers join the two snapshots only; the saved identifier is StableMonitorId.
	std::map<TargetKey, TargetIdentity> stableIds;
	try
	{
		using namespace winrt::Windows::Devices::Display::Core;
		auto manager = DisplayManager::Create(DisplayManagerOptions::None);
		for (const auto& target : manager.GetCurrentTargets())
		{
			try
			{
				auto adapter = target.Adapter().Id();
				auto id = target.StableMonitorId();
				auto devicePath = target.DeviceInterfacePath();
				if (!id.empty() && !devicePath.empty())
					stableIds.emplace(TargetKey{ adapter.LowPart, adapter.HighPart, target.AdapterRelativeId() }, TargetIdentity{ id.c_str(), devicePath.c_str() });
			}
			catch (const winrt::hresult_error&)
			{
				// A target can disappear while the topology is being enumerated.
			}
		}
	}
	catch (const winrt::hresult_error&)
	{
		// Unsupported OS/session or a transient discovery failure: fail closed,
		// rather than selecting a different monitor by its current DISPLAY number.
		return {};
	}

	std::vector<DISPLAYCONFIG_PATH_INFO> paths;
	std::vector<DISPLAYCONFIG_MODE_INFO> modes;
	LONG status = ERROR_INSUFFICIENT_BUFFER;
	for (int attempt = 0; attempt < 3 && status == ERROR_INSUFFICIENT_BUFFER; ++attempt)
	{
		UINT32 pathCount = 0, modeCount = 0;
		if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS)
			return {};
		paths.resize(pathCount);
		modes.resize(modeCount);
		status = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr);
		if (status == ERROR_SUCCESS)
			paths.resize(pathCount);
	}
	if (status != ERROR_SUCCESS)
		return {};

	std::vector<Monitor> monitors;
	for (const auto& path : paths)
	{
		DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
		source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
		source.header.size = sizeof(source);
		source.header.adapterId = path.sourceInfo.adapterId;
		source.header.id = path.sourceInfo.id;
		if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS)
			continue;

		Monitor monitor;
		monitor.adapterId = path.sourceInfo.adapterId;
		monitor.sourceName = source.viewGdiDeviceName;

		DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
		target.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
		target.header.size = sizeof(target);
		target.header.adapterId = path.targetInfo.adapterId;
		target.header.id = path.targetInfo.id;
		const bool targetResolved = DisplayConfigGetDeviceInfo(&target.header) == ERROR_SUCCESS;
		if (targetResolved)
		{
			monitor.friendlyName = target.monitorFriendlyDeviceName;
		}
		auto found = stableIds.find(TargetKey{ path.targetInfo.adapterId.LowPart, path.targetInfo.adapterId.HighPart, path.targetInfo.id });
		// Connector IDs can be reused during hotplug between the two snapshots.
		// The interface path is only a consistency guard, never a persisted key.
		if (targetResolved && found != stableIds.end() && target.monitorDevicePath[0] != L'\0' &&
			CompareStringOrdinal(found->second.devicePath.c_str(), -1, target.monitorDevicePath, -1, TRUE) == CSTR_EQUAL)
			monitor.stableId = found->second.stableId;
		// Keep even unresolved targets so a cloned source cannot look unambiguous.
		monitors.push_back(std::move(monitor));
	}
	return monitors;
}

std::wstring MonitorIdentity::deviceKey(const std::vector<Monitor>& monitors, const LUID& adapterId, const std::wstring& sourceName)
{
	const Monitor* match = nullptr;
	for (const auto& monitor : monitors)
	{
		if (sameAdapter(monitor.adapterId, adapterId) && monitor.sourceName == sourceName)
		{
			if (match != nullptr)
				return {};
			match = &monitor;
		}
	}
	if (match == nullptr || match->stableId.empty())
		return {};

	const auto count = std::count_if(monitors.begin(), monitors.end(), [match](const Monitor& monitor)
	{
		return monitor.stableId == match->stableId;
	});
	return count == 1 ? L"MONITOR:" + match->stableId : std::wstring();
}
