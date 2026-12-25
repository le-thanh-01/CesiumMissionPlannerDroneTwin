// DroneTwin.Build.cs
// Doi "DroneTwin" thanh ten project that cua ban o ca ten file lan ten class.

using UnrealBuildTool;

public class DroneTwin : ModuleRules
{
	public DroneTwin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// ------------------------------------------------------------------
		// BAT BUOC khi include header cua Cesium.
		// Cesium native (CesiumGeospatial/Ellipsoid.h ...) dung std::optional,
		// von la C++17. UE 4.27 mac dinh bien dich module game bang C++14 nen
		// se bao: "The contents of <optional> are available only with C++17".
		// Hai dong duoi day mirror dung cau hinh cua module CesiumRuntime.
		// ------------------------------------------------------------------
		CppStandard = CppStandardVersion.Cpp17;
		bEnableExceptions = true;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",

			// Can cho FSocket / FUdpSocketBuilder / FUdpSocketReceiver
			"Networking",
			"Sockets",

			// Can cho ACesiumGeoreference
			"CesiumRuntime",
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		// [CLAUDE-GENERATED] BEGIN: module can cho ABridgeMode (BridgeMode.h/.cpp) ----------------
		// O DAU : cuoi constructor cua module DroneTwin.
		// VI SAO: UMG/Slate/SlateCore cho UUserWidget, UWidgetComponent (menu 3D) va FSlateApplication
		//   (focus sau hop thoai chon file). Cac header cua ABridgeMode include UUserWidget nen UMG phai
		//   la Public dependency.
		PublicDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore" });

		// DesktopPlatform (hop thoai chon file .tlog cua he dieu hanh) la module Developer: chi co khi
		// build co cong cu phat trien (Editor, Development). Voi Shipping/Test thi khong co => ABridgeMode
		// tu roi ve duong dan TlogPath khai bao trong Details. Macro duoc kiem tra trong BridgeMode.cpp.
		if (Target.bBuildDeveloperTools)
		{
			PrivateDependencyModuleNames.Add("DesktopPlatform");
			PublicDefinitions.Add("BRIDGEMODE_HAS_DESKTOP_PLATFORM=1");
		}
		else
		{
			PublicDefinitions.Add("BRIDGEMODE_HAS_DESKTOP_PLATFORM=0");
		}
        // [CLAUDE-GENERATED] END -------------------------------------------------------------------
        PrivateDependencyModuleNames.Add("AssetRegistry");
    }
}