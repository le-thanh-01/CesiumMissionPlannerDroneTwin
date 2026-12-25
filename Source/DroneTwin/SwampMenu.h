// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Co the xoa nguyen file neu khong dung nua.
//
// SwampMenu.h  (Turn 2)
//   ASwampPreviewRig : "phong chup" an, dat rat xa the gioi. 1 UStaticMeshComponent + 1
//                      USceneCaptureComponent2D + 2 den diem. Chi chup KHI duoc goi (khong chup
//                      moi frame), chi hien thi mesh duoc chon (show-only list).
//   ASwampMenu       : actor dat 1 cai trong level. Bam F gan BP_WorkBench => mo menu cau hinh
//                      SwampDrone, ve bang Slate thuan (khong Blueprint), dung style mac dinh cua UE4.
//
// Menu goi API cong khai cua ASwampManager (SwampDrone.h):
//   bSwampEnabled, GetConfigsMutable(), DeleteDrone(), DeleteAllDrones(), SaveAndApply(),
//   IsPilotNearWorkbench(), GetDrones(), GetPortForId(), GetPaletteColorForId().
//
// Trang 1 = tong quan (bat/tat, so luong N, xoa tung drone / xoa het, Save).
// Trang 2..N+1 = cau hinh tung SwampDrone (khung, dong co + anh xem truoc, camera, noi suy, ...).
// ========================================================================================

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Styling/SlateBrush.h"
#include "UObject/SoftObjectPath.h"
#include "SwampDrone.h"   // FSwampDroneConfig, ASwampManager
#include "SwampMenu.generated.h"

class APlayerController;
class SBox;
class SWidget;
class UInputComponent;
class UPointLightComponent;
class USceneCaptureComponent2D;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

/** 1 muc trong danh sach chon mesh (tim bang Asset Registry duoi /Game/DroneMesh). */
struct FSwampMeshOption
{
	FString Name;
	FSoftObjectPath Path;
};

// ---------------------------------------------------------------------------------------
// ASwampPreviewRig
// ---------------------------------------------------------------------------------------

/**
 * Chup 1 UStaticMesh vao 1 UTextureRenderTarget2D, 1 lan moi lan goi CaptureMesh().
 * Dat actor nay rat xa the gioi (ASwampMenu::PreviewRigLocation) de den cua no khong anh huong canh that,
 * va dung show-only list de chi mesh xem truoc xuat hien trong anh.
 */
UCLASS()
class DRONETWIN_API ASwampPreviewRig : public AActor
{
	GENERATED_BODY()

public:
	ASwampPreviewRig();

	/** Goi 1 lan sau khi spawn. bUnlit: tat chieu sang (chi hien mau goc). ExposureBias: bu sang (EV, am = toi hon). */
	void Configure(bool bInUnlit, float InExposureBias);

	/**
	 * Chup Mesh vao Target. Mesh = nullptr => xoa Target ve mau nen va tra false (UI hien chu thay the).
	 * Tra true neu da chup.
	 */
	bool CaptureMesh(UStaticMesh* Mesh, UTextureRenderTarget2D* Target);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Swamp|Preview")
		UStaticMeshComponent* PreviewMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Swamp|Preview")
		USceneCaptureComponent2D* Capture = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Swamp|Preview")
		UPointLightComponent* KeyLight = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Swamp|Preview")
		UPointLightComponent* FillLight = nullptr;
};

// ---------------------------------------------------------------------------------------
// ASwampMenu
// ---------------------------------------------------------------------------------------

/**
 * Dat 1 actor ASwampMenu trong level (canh ASwampManager). Khong can Blueprint.
 * Menu mo bang F khi pilot (BP_pilot) dung trong ban kinh workbench (bounds + WorkbenchInteractExtra cua manager).
 */
UCLASS()
class DRONETWIN_API ASwampMenu : public AActor
{
	GENERATED_BODY()

public:
	ASwampMenu();

	/** Manager. De trong => tu tim ASwampManager dau tien trong level luc BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Menu")
		ASwampManager* Manager = nullptr;

	/** Kich thuoc khung menu (pixel, truoc khi nhan MenuUIScale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Menu")
		FVector2D MenuSize = FVector2D(1040.f, 700.f);

	/** He so phong to chung (man hinh 4K co the dat 1.5 - 2.0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Menu", meta = (ClampMin = "0.5", ClampMax = "4"))
		float MenuUIScale = 1.f;

	/** Z-Order trong viewport (log = 3, prompt = 5, wd_help = 10). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Menu")
		int32 MenuZOrder = 15;

	/** Dong menu khi pilot roi workbench hoac doi sang drone (Tab). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Menu")
		bool bAutoCloseWhenAway = true;

	/** Thu muc quet static mesh cho danh sach chon khung/dong co. */
	UPROPERTY(EditAnywhere, Category = "SwampMenu")
	FString FrameMeshSearchPath;

	UPROPERTY(EditAnywhere, Category = "SwampMenu")
	FString MotorMeshSearchPath;

		TArray<TSharedPtr<FSwampMeshOption>> FrameMeshOptions;
		TArray<TSharedPtr<FSwampMeshOption>> MotorMeshOptions;

	// --- anh xem truoc ---
	/** Do phan giai render target (pixel, vuong). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Preview", meta = (ClampMin = "64", ClampMax = "1024"))
		int32 PreviewResolution = 256;

	/** Kich thuoc hien thi trong menu (pixel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Preview", meta = (ClampMin = "64"))
		float PreviewDisplaySize = 220.f;

	/** Vi tri "phong chup" (cm). Phai o rat xa/duoi the gioi. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Preview")
		FVector PreviewRigLocation = FVector(0.f, 0.f, -500000.f);

	/** true: khong chieu sang (chi mau goc, phang) - dung neu anh lit bi chay/den. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Preview")
		bool bPreviewUnlit = false;

	/** Bu sang (EV, che do exposure thu cong). Anh qua sang => giam (vi du -3); qua toi => tang. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Preview")
		float PreviewExposureBias = -2.f;

	UFUNCTION(BlueprintCallable, Category = "Swamp|Menu")
		void OpenMenu();

	UFUNCTION(BlueprintCallable, Category = "Swamp|Menu")
		void CloseMenu();

	UFUNCTION(BlueprintCallable, Category = "Swamp|Menu")
		void ToggleMenu();

	UFUNCTION(BlueprintPure, Category = "Swamp|Menu")
		bool IsMenuOpen() const { return bMenuOpen; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// --- khoi tao / input ---
	APlayerController* GetLocalPC() const;
	void BindInput();
	void HandleKeyF();
	void CreatePreviewResources();
	void RefreshMeshOptions();
	TSharedPtr<FSwampMeshOption> FindOrAddOption(const TSoftObjectPtr<UStaticMesh>& Mesh, bool bFrame);

	// --- trang thai menu ---
	void ApplyOpenInputMode(APlayerController* PC);
	void RestoreInputMode();
	void GoToPage(int32 NewPage);
	int32 GetPageCount() const;
	void SetWorkingCount(int32 NewCount);
	void DoSave();
	void DoDeleteOne(int32 OneBasedId);
	void DoDeleteAll();
	void UpdatePreview(bool bFrame, int32 DroneIndex);

	// --- Slate ---
	TSharedRef<SWidget> BuildRoot();
	TSharedRef<SWidget> BuildHeader();
	void RebuildContent();
	TSharedRef<SWidget> BuildOverviewPage();
	TSharedRef<SWidget> BuildDronePage(int32 Index);
	TSharedRef<SWidget> MakeMeshCombo(bool bFrame, int32 Index);
	TSharedRef<SWidget> MakePreviewPanel(bool bFrame);

	// --- du lieu ---
	bool bMenuOpen = false;
	bool bPendingToggle = false;
	bool bPrevShowCursor = false;
	bool bIgnoreInputApplied = false;
	bool bWorkbenchWarned = false;
	int32 PageIndex = 0;
	float RecaptureTimer = 0.f;

	bool bWorkingEnabled = false;
	TArray<FSwampDroneConfig> WorkingConfigs;
	FText StatusText;

	TArray<TSharedPtr<FSwampMeshOption>> MeshOptions;

	bool bFrameHasMesh = false;
	bool bMotorHasMesh = false;
	FSlateBrush FrameBrush;
	FSlateBrush MotorBrush;

	TSharedPtr<SWidget> RootWidget;
	TSharedPtr<SBox> ContentBox;

	UPROPERTY(Transient)
		UInputComponent* KeyInputComponent = nullptr;

	UPROPERTY(Transient)
		APlayerController* BoundController = nullptr;

	UPROPERTY(Transient)
		ASwampPreviewRig* Rig = nullptr;

	UPROPERTY(Transient)
		UTextureRenderTarget2D* FrameRT = nullptr;

	UPROPERTY(Transient)
		UTextureRenderTarget2D* MotorRT = nullptr;
};
