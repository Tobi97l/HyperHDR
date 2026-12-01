#include <grabber/windows/DX/MonitorIdentity.h>

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <dxgi1_2.h>
#include <wrl/client.h>

namespace
{
	void expect(bool condition, const char* message)
	{
		if (!condition)
			throw std::runtime_error(message);
	}
}

int main(int argc, char** argv)
{
	using namespace MonitorIdentity;
	if (argc == 2 && std::string(argv[1]) == "--list")
	{
		const auto monitors = enumerate();
		for (const auto& monitor : monitors)
			std::wcout << monitor.sourceName << L" | " << monitor.friendlyName << L" | "
				<< deviceKey(monitors, monitor.adapterId, monitor.sourceName) << L'\n';
		return monitors.empty() ? 1 : 0;
	}

	try
	{
		if (argc == 2 && std::string(argv[1]) == "--check-dxgi")
		{
			using Microsoft::WRL::ComPtr;
			const auto monitors = enumerate();
			ComPtr<IDXGIFactory1> factory;
			expect(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))), "Create DXGI factory");
			unsigned matched = 0;
			ComPtr<IDXGIAdapter1> adapter;
			for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i)
			{
				DXGI_ADAPTER_DESC1 adapterDescription{};
				expect(SUCCEEDED(adapter->GetDesc1(&adapterDescription)), "Read DXGI adapter");
				ComPtr<IDXGIOutput> output;
				for (UINT j = 0; adapter->EnumOutputs(j, &output) != DXGI_ERROR_NOT_FOUND; ++j)
				{
					DXGI_OUTPUT_DESC description{};
					expect(SUCCEEDED(output->GetDesc(&description)), "Read DXGI output");
					if (!description.AttachedToDesktop)
						continue;
					const auto key = deviceKey(monitors, adapterDescription.AdapterLuid, description.DeviceName);
					expect(!key.empty(), "Every extended-desktop DXGI output needs a unique stable identity");
					++matched;
				}
			}
			expect(matched > 0, "At least one attached DXGI output required for the live test");
			std::cout << "Matched " << matched << " live DXGI outputs to stable monitor IDs.\n";
			return 0;
		}

		const LUID gpu{ 12, 34 };
		const LUID otherGpu{ 56, 78 };
		const std::wstring display1 = LR"(\\.\DISPLAY1)";
		const std::wstring display2 = LR"(\\.\DISPLAY2)";
		std::vector<Monitor> monitors{
			{ gpu, display1, L"opaque:Monitor-A/Serial123", L"Identical model" },
			{ gpu, display2, L"opaque:Monitor-B/Serial456", L"Identical model" }
		};
		const auto selected = deviceKey(monitors, gpu, display1);
		expect(selected == L"MONITOR:opaque:Monitor-A/Serial123", "Keep the Windows ID opaque");
		expect(selected != deviceKey(monitors, gpu, display2), "Identical models remain distinct");

		std::swap(monitors[0].sourceName, monitors[1].sourceName);
		std::reverse(monitors.begin(), monitors.end());
		expect(selected == deviceKey(monitors, gpu, display2), "Selection follows monitor after GDI renumbering/reordering");
		expect(selected != deviceKey(monitors, gpu, display1), "Old DISPLAY slot must not match");

		monitors[1].adapterId = otherGpu;
		expect(selected == deviceKey(monitors, otherGpu, display2), "GPU changes do not enter the saved key");
		expect(deviceKey(monitors, gpu, display2).empty(), "Use adapter LUID when resolving DXGI output");

		monitors.erase(monitors.begin() + 1);
		expect(deviceKey(monitors, gpu, display2).empty(), "Disconnected selected monitor has no fallback");
		expect(deviceKey({}, gpu, display1).empty(), "Discovery failure has no DISPLAY fallback");
		monitors[0].stableId.clear();
		expect(deviceKey(monitors, gpu, display1).empty(), "Missing stable ID is not persisted as DISPLAY number");

		monitors = { { gpu, display1, L"duplicate", L"A" }, { gpu, display2, L"duplicate", L"B" } };
		expect(deviceKey(monitors, gpu, display1).empty(), "Duplicate Windows IDs must not select arbitrarily");
		expect(deviceKey(monitors, gpu, display2).empty(), "Both ambiguous IDs are rejected");

		monitors = { { gpu, display1, L"A", L"A" }, { gpu, display1, L"B", L"B" } };
		expect(deviceKey(monitors, gpu, display1).empty(), "Cloned sources cannot identify one physical monitor");
		monitors[1].stableId.clear();
		expect(deviceKey(monitors, gpu, display1).empty(), "Unresolved clone must not hide source ambiguity");
		monitors[1].adapterId = otherGpu;
		expect(deviceKey(monitors, gpu, display1) == L"MONITOR:A", "Same source name on another adapter is not a clone");

		std::cout << "All monitor identity regression checks passed.\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
