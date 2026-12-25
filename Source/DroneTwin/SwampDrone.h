// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Co the xoa nguyen file neu khong dung nua.
//
// SwampDrone.h  (Turn 1)
//   ASwampDrone   : pawn drone "swamp" - CHI NHAN telemetry (UDP), khong nhan phim/tay cam.
//   ASwampManager : quan ly mang SwampDrone (spawn quanh BP_SwampBase, danh so lai, cong UDP,
//                   mau cot sang), chuyen camera bang ',' '.' va Tab, widget goc duoi-trai.
//   USwampViewIndicatorWidget : widget C++ thuan (WidgetTree) hien camera dang xem.
//
// Menu cau hinh o BP_WorkBench (phim F) nam o SwampMenu.h/.cpp (Turn 2) va chi goi API cong
// khai cua ASwampManager (SetSwampEnabled, SetDroneCount, DeleteDrone, DeleteAllDrones,
// SaveAndApply, GetConfigsMutable, IsPilotNearWorkbench ...).
//
// Khong sua ADronePawn: SwampDrone tu co bo nhan UDP rieng, chi tai dung cac kieu cong khai
// trong DronePawn.h (FDroneStatePacket, DRONE_STATE_MAGIC) va doc thuoc tinh cong khai
// ADronePawn::AltitudeOffset.
// ========================================================================================

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Blueprint/UserWidget.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"   // TSoftObjectPtr<UMaterialInterface> trong ASwampDrone
#include "UObject/SoftObjectPtr.h"
#include "DronePawn.h"            // FDroneStatePacket, DRONE_STATE_MAGIC (kieu cong khai)
#include "SwampDrone.generated.h"

class ACesiumGeoreference;
class UCameraComponent;
class UInputComponent;
class UMaterialInterface;
class USpringArmComponent;
class UStaticMeshComponent;
class UTextBlock;
class APlayerController;
class ASwampDrone;

// ---------------------------------------------------------------------------------------
// Cau hinh tung SwampDrone (menu o Turn 2 se chinh cac truong nay)
// ---------------------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct FSwampDroneConfig
{
	GENERATED_BODY()

	/** Khung drone. Mac dinh /Game/DroneMesh/droneframe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Mesh")
		TSoftObjectPtr<UStaticMesh> FrameMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/DroneMesh/droneframe.droneframe")));

	/** Dong co + canh quat (dung cho ca 4 dong co). Mac dinh /Game/DroneMesh/dronemotor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Mesh")
		TSoftObjectPtr<UStaticMesh> MotorMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/DroneMesh/dronemotor.dronemotor")));

	/** Ti le chung cua khung (relative scale). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Mesh", meta = (ClampMin = "0.01"))
		float MeshScale = 1.f;

	/**
	 * Vi tri dong co 1..4 (cm, theo toa do cuc bo cua khung) KHI khung khong co socket Motor1..Motor4.
	 * Thu tu ArduCopter quad X: 1 = truoc-phai, 2 = sau-trai, 3 = truoc-trai, 4 = sau-phai.
	 * Mac dinh gia dinh mui drone huong theo +Y cuc bo (YawOffsetDeg = -90, giong MainDrone).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Mesh")
		TArray<FVector> MotorFallbackOffsets;

	/** Khoang cach camera TPV phia sau drone (cm) - do dai spring arm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Camera", meta = (ClampMin = "20"))
		float ViewDistance = 450.f;

	/** Do cao camera so voi tam drone (cm) - SocketOffset.Z cua spring arm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Camera")
		float CameraHeight = 95.f;

	/** Goc nghieng xuong cua camera (do, am = nhin xuong). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Camera")
		float CameraPitchDeg = -15.f;

	/** Toc do noi suy vi tri / goc quay (giong ADronePawn). 0 = dat thang, khong noi suy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Tuning", meta = (ClampMin = "0"))
		float LocationInterpSpeed = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Tuning", meta = (ClampMin = "0"))
		float RotationInterpSpeed = 12.f;

	/** Bu huong mui mesh so voi heading (giong ADronePawn::YawOffsetDeg, mac dinh -90). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Tuning")
		float YawOffsetDeg = -90.f;

	/**
	 * Cung quy uoc voi ADronePawn: do cao dat len Cesium = AltMSL - AltitudeOffset.
	 * Neu bInheritAltitudeOffsetFromMainDrone = true thi dung gia tri cua MainDrone (khuyen dung, de
	 * SwampDrone nam cung mat dat voi MainDrone); neu false thi dung gia tri duoi day.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Tuning")
		bool bInheritAltitudeOffsetFromMainDrone = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Tuning")
		float AltitudeOffset = 22.f;

	/** Toc do quay toi da cua canh quat (do/giay) khi PWM = MotorPwmMax. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Tuning", meta = (ClampMin = "0"))
		float MaxPropSpinDegPerSec = 4000.f;

	/** Bat/tat cot sang (component Light_pillar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Light")
		bool bShowLightPillar = true;

	/** true: tu gan mau theo bang mau cua manager (theo so thu tu). false: dung LightColor ben duoi. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Light")
		bool bAutoLightColor = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Light")
		FLinearColor LightColor = FLinearColor(0.f, 1.f, 1.f, 1.f);

	/** Do sang (float thu 4 cua Custom Primitive Data, tham so Brightness cua material Light_pillar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Light", meta = (ClampMin = "0"))
		float LightBrightness = 1.f;

	FSwampDroneConfig()
	{
		const float D = 20.f;   // nua khoang cach giua cac dong co (cm)
		MotorFallbackOffsets.Add(FVector(-D,  D, 5.f));   // 1: truoc-phai
		MotorFallbackOffsets.Add(FVector( D, -D, 5.f));   // 2: sau-trai
		MotorFallbackOffsets.Add(FVector( D,  D, 5.f));   // 3: truoc-trai
		MotorFallbackOffsets.Add(FVector(-D, -D, 5.f));   // 4: sau-phai
	}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSwampChangedSignature);

// ---------------------------------------------------------------------------------------
// Widget goc duoi-trai: dang xem camera cua ai (Pilot / MainDrone / SwampDrone N)
// ---------------------------------------------------------------------------------------

/** Widget C++ thuan: cay widget duoc dung trong NativeOnInitialized (khong can Blueprint). */
UCLASS()
class DRONETWIN_API USwampViewIndicatorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Doi dong chu. Chi cap nhat khi noi dung thay doi. */
	void SetLabel(const FString& InLabel);

	/** Co chu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|HUD")
		int32 FontSize = 20;

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(Transient)
		UTextBlock* LabelText = nullptr;

	FString CachedLabel;
};

// ---------------------------------------------------------------------------------------
// ASwampDrone
// ---------------------------------------------------------------------------------------

/**
 * Drone chi-quan-sat: nhan goi STATE (cung dinh dang voi MainDrone) qua UDP tren cong rieng, dat vi tri
 * len ban do Cesium, quay canh quat. KHONG co SetupPlayerInputComponent nen khong the dieu khien bang
 * phim/tay cam. Tick thap (mac dinh 25 Hz) va gioi han so goi xu ly moi tick de nhe hon MainDrone.
 */
UCLASS()
class DRONETWIN_API ASwampDrone : public APawn
{
	GENERATED_BODY()

public:
	ASwampDrone();

	/** So thu tu (1-based), cong UDP, cau hinh, mau cot sang. Chua mo socket (goi StartTelemetry sau). */
	void Configure(int32 InId, int32 InPort, const FSwampDroneConfig& InConfig, const FLinearColor& InAutoColor,
		int32 InMaxPacketsPerTick, float InTickHz, ADronePawn* InMainDrone);

	void StartTelemetry();
	void StopTelemetry();

	/** Dat vi tri cho (chi hieu luc truoc khi nhan goi dau tien). */
	void SetSlotTransform(const FTransform& InSlot);

	int32 GetSwampId() const { return SwampId; }
	int32 GetPort() const { return Port; }
	bool HasTelemetry() const { return bHasPacket; }
	bool IsLinkAlive() const { return bLinkAlive; }
	const FSwampDroneConfig& GetConfig() const { return Config; }
	FString GetLabel() const;

	virtual void Tick(float DeltaSeconds) override;

	// --- thanh phan ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Swamp")
		USceneComponent* RootScene = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Swamp")
		UStaticMeshComponent* FrameComp = nullptr;

	/** Component cot sang, ten "Light_pillar" nhu o BP_DJINeo2. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Swamp")
		UStaticMeshComponent* LightPillarComp = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Swamp")
		USpringArmComponent* SpringArm = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Swamp")
		UCameraComponent* Camera = nullptr;

	// --- cot sang: mac dinh la asset co san cua du an ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Light")
		TSoftObjectPtr<UStaticMesh> PillarMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/light_pillar/SM_Light_Pillar.SM_Light_Pillar")));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Light")
		TSoftObjectPtr<UMaterialInterface> PillarMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/light_pillar/MI_LiP_Solid.MI_LiP_Solid")));

	/** Toa do/ti le tuong doi cua cot sang (theo BP_DJINeo2: goc (0,0,0), ti le 20000). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Light")
		FVector PillarRelativeLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Light")
		FVector PillarRelativeScale = FVector(20000.f, 20000.f, 20000.f);

	/** Chi so Custom Primitive Data cua Light_Color (material Light_pillar): RGB o [0..2], Brightness o [3]. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Light")
		int32 LightPrimitiveDataIndex = 0;

	/** Thoi gian (s) khong co goi thi coi la mat lien ket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Network", meta = (ClampMin = "0.1"))
		float LinkTimeoutSeconds = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Tuning")
		float MotorPwmMin = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Tuning")
		float MotorPwmMax = 2000.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ApplyVisualConfig();
	void ApplyLightConfig();
	void ApplyCameraConfig();
	void PollSocket();
	void ApplyTelemetry(float DeltaSeconds);
	void ResolveGeoreference();
	FVector GeoToUnreal(double Lon, double Lat, double HeightMeters) const;

	FSwampDroneConfig Config;
	FLinearColor AppliedLightColor = FLinearColor::White;
	int32 SwampId = 0;
	int32 Port = 0;
	int32 MaxPacketsPerTick = 8;
	int32 MotorRebuildCounter = 0;

	TWeakObjectPtr<ADronePawn> MainDrone;

	UPROPERTY(Transient)
		ACesiumGeoreference* Georeference = nullptr;

	UPROPERTY(Transient)
		TArray<UStaticMeshComponent*> MotorComps;

	FSocket* RecvSocket = nullptr;

	FDroneStatePacket LatestPacket;
	bool bHasPacket = false;
	bool bSnapNext = true;
	bool bLinkAlive = false;
	uint32 LastSeq = 0;
	double LastPacketTime = 0.0;
	double LastGeoreferenceSearch = 0.0;
	FTransform SlotTransform;
};

// ---------------------------------------------------------------------------------------
// ASwampManager
// ---------------------------------------------------------------------------------------

/**
 * Dat 1 actor ASwampManager trong level (cho nao cung duoc). No tim BP_SwampBase, BP_WorkBench,
 * MainDrone; spawn/xoa/danh so lai SwampDrone; xu ly phim ',' '.' 'Tab'; hien widget goc duoi-trai.
 */
UCLASS()
class DRONETWIN_API ASwampManager : public AActor
{
	GENERATED_BODY()

public:
	ASwampManager();

	// ----------------------------------------------------------------------------------
	// Tham chieu (de trong = tu tim luc BeginPlay)
	// ----------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|References")
		AActor* SwampBase = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|References")
		AActor* Workbench = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|References")
		ADronePawn* MainDrone = nullptr;

	/** Ten lop de tim du phong khi chua gan: BP_SwampBase (asset /Game/BP_SwampBase). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|References")
		FString SwampBaseClassName = TEXT("BP_SwampBase_C");

	/** Ten lop de tim du phong: BP_WorkBench (asset /Game/BP_WorkBench). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|References")
		FString WorkbenchClassName = TEXT("BP_WorkBench_C");

	/** Neu gan: pilot = IsA(lop nay). Bo trong: moi ACharacter khong phai ADronePawn la pilot (BP_pilot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|References")
		TSubclassOf<APawn> PilotClassOverride;

	// ----------------------------------------------------------------------------------
	// Danh sach / cau hinh
	// ----------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Config")
		bool bSwampEnabled = false;

	/** Khi BeginPlay, neu bat va Configs trong thi tao san so luong nay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Config", meta = (ClampMin = "0"))
		int32 InitialDroneCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Config", meta = (ClampMin = "1", ClampMax = "32"))
		int32 MaxDrones = 8;

	/** Mau cau hinh cho drone moi them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Config")
		FSwampDroneConfig DefaultConfig;

	/** Cau hinh tung drone (phan tu 0 = SwampDrone 1 ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Config")
		TArray<FSwampDroneConfig> Configs;

	/** Bang mau cot sang, gan lan luot theo so thu tu (vong lai neu nhieu hon bang). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swamp|Config")
		TArray<FLinearColor> LightPalette;

	// ----------------------------------------------------------------------------------
	// Mang / hieu nang
	// ----------------------------------------------------------------------------------
	/** Cong UDP cua SwampDrone 1. SwampDrone k dung BasePort + (k-1). MainDrone dung 14560/14561. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Network", meta = (ClampMin = "1024", ClampMax = "65500"))
		int32 BasePort = 14570;

	/** Tan so Tick cua moi SwampDrone (Hz). MainDrone chay moi frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Network", meta = (ClampMin = "1", ClampMax = "60"))
		float SwampTickHz = 25.f;

	/** Toi da bao nhieu goi UDP moi SwampDrone xu ly trong 1 tick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Network", meta = (ClampMin = "1", ClampMax = "64"))
		int32 MaxPacketsPerTick = 8;

	// ----------------------------------------------------------------------------------
	// Bo tri quanh BP_SwampBase
	// ----------------------------------------------------------------------------------
	/** true: ban kinh vong = max(Extent.X, Extent.Y) cua SwampBase * RingRadiusBoundsFactor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Layout")
		bool bRingRadiusFromBounds = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Layout", meta = (ClampMin = "0.1"))
		float RingRadiusBoundsFactor = 0.65f;

	/** Ban kinh co dinh (cm) khi khong dung bounds hoac khong tim thay SwampBase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Layout", meta = (ClampMin = "10"))
		float FixedRingRadius = 200.f;

	/** Do cao so voi mat tren cua SwampBase (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Layout")
		float SpawnHeightAboveBase = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Layout")
		float RingStartAngleDeg = 0.f;

	// ----------------------------------------------------------------------------------
	// Camera / HUD / Workbench
	// ----------------------------------------------------------------------------------
	/** Thoi gian blend (s) khi doi camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Camera", meta = (ClampMin = "0"))
		float ViewBlendTime = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|HUD")
		bool bShowViewIndicator = true;

	/** Z-Order cua widget goc duoi-trai (log = 3, prompt = 5, wd_help = 10). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|HUD")
		int32 ViewIndicatorZOrder = 4;

	/** Khoang cach them (cm) ngoai bounds cua Workbench de pilot duoc phep mo menu bang F. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Swamp|Workbench", meta = (ClampMin = "0"))
		float WorkbenchInteractExtra = 400.f;

	UPROPERTY(BlueprintAssignable, Category = "Swamp")
		FSwampChangedSignature OnSwampChanged;

	// ----------------------------------------------------------------------------------
	// API (menu Turn 2 se dung)
	// ----------------------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Swamp")
		void SetSwampEnabled(bool bEnable);

	UFUNCTION(BlueprintPure, Category = "Swamp")
		bool IsSwampEnabled() const { return bSwampEnabled; }

	/** Doi so luong trong danh sach cau hinh (them = DefaultConfig, bot = cat cuoi). Chua spawn cho den SaveAndApply. */
	UFUNCTION(BlueprintCallable, Category = "Swamp")
		void SetDroneCount(int32 NewCount);

	UFUNCTION(BlueprintPure, Category = "Swamp")
		int32 GetDroneCount() const { return Configs.Num(); }

	/** Xoa SwampDrone theo so thu tu 1-based; cac drone con lai tu danh so lai 1,2,3... va doi cong tuong ung. */
	UFUNCTION(BlueprintCallable, Category = "Swamp")
		void DeleteDrone(int32 OneBasedId);

	UFUNCTION(BlueprintCallable, Category = "Swamp")
		void DeleteAllDrones();

	/** Ap dung toan bo Configs: spawn/cap nhat/xoa SwampDrone, gan mau + cong, mo socket. */
	UFUNCTION(BlueprintCallable, Category = "Swamp")
		void SaveAndApply();

	TArray<FSwampDroneConfig>& GetConfigsMutable() { return Configs; }
	const TArray<ASwampDrone*>& GetDrones() const { return Drones; }

	UFUNCTION(BlueprintPure, Category = "Swamp")
		int32 GetPortForId(int32 OneBasedId) const { return BasePort + FMath::Max(0, OneBasedId - 1); }

	UFUNCTION(BlueprintPure, Category = "Swamp")
		FLinearColor GetPaletteColorForId(int32 OneBasedId) const;

	/** Pilot dang dieu khien (BP_pilot) va dung trong pham vi workbench (bounds + WorkbenchInteractExtra)? */
	UFUNCTION(BlueprintPure, Category = "Swamp")
		bool IsPilotNearWorkbench() const;

	UFUNCTION(BlueprintPure, Category = "Swamp")
		bool IsObservingSwamp() const { return bObserving; }

	UFUNCTION(BlueprintCallable, Category = "Swamp")
		void CycleObserve(int32 Direction);

	UFUNCTION(BlueprintCallable, Category = "Swamp")
		void StopObserving();

	bool IsPilotPawn(const APawn* Pawn) const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EAction : uint8 { Prev, Next, ExitObserve };

	APlayerController* GetLocalPC() const;
	void ResolveReferences();
	void EnsureControllerBound();
	void HandleKeyComma();
	void HandleKeyPeriod();
	void HandleExitObserve();
	void ProcessActions();
	void StartObserving(ASwampDrone* Target);
	void RefreshHud(bool bForce);
	FString ComputeViewLabel() const;
	FTransform ComputeSlotTransform(int32 Index0, int32 Count) const;
	void RenumberAndRebind();
	void DestroyDroneActor(int32 Index0);
	void DestroyAllDroneActors();
	void NotifyChanged();

	UPROPERTY(Transient)
		TArray<ASwampDrone*> Drones;

	TWeakObjectPtr<ASwampDrone> ObservedDrone;
	bool bObserving = false;          // dang quan sat 1 SwampDrone
	bool bObserveInputPushed = false; // ObserveInputComponent dang nam trong input stack
	TArray<EAction> PendingActions;

	UPROPERTY(Transient)
		USwampViewIndicatorWidget* ViewIndicator = nullptr;

	UPROPERTY(Transient)
		UInputComponent* KeyInputComponent = nullptr;

	UPROPERTY(Transient)
		UInputComponent* ObserveInputComponent = nullptr;

	UPROPERTY(Transient)
		APlayerController* BoundController = nullptr;

	float HudTimer = 0.f;
	FString LastHudLabel;
};
