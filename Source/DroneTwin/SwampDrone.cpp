// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Xem chu thich dau SwampDrone.h.
//
// SwampDrone.cpp (Turn 1)
//   Phan 1: widget goc duoi-trai + ASwampDrone
//   Phan 2: ASwampManager (tham chieu, input, camera, danh sach, bo tri)
// ========================================================================================

#include "SwampDrone.h"

#include "CesiumGeoreference.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/CameraComponent.h"
#include "Common/UdpSocketBuilder.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/InputComponent.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Interfaces/IPv4/IPv4Endpoint.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogSwamp, Log, All);

namespace SwampPrivate
{
	/** Khoa AddOnScreenDebugMessage rieng, khong trung 101..110 (ADronePawn) va 9531 (BridgeMode). */
	constexpr uint64 HintMessageKey = 9610;
}

// =========================================================================================
//  USwampViewIndicatorWidget
// =========================================================================================

void USwampViewIndicatorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (!WidgetTree)
	{
		UE_LOG(LogSwamp, Error, TEXT("USwampViewIndicatorWidget: WidgetTree null - khong dung duoc widget."));
		return;
	}
	if (WidgetTree->RootWidget)
	{
		return; // da co cay widget (vi du da duoc dung boi mot Blueprint con)
	}

	// Goc: Canvas Panel, khong bao gio nhan chuot / hit-test.
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SwampHudRoot"));
	WidgetTree->RootWidget = Root;
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);

	// Khung nho goc duoi-trai: Overlay gom nen toi mo + chu.
	UOverlay* Panel = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SwampHudPanel"));
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.f, 1.f, 0.f, 1.f));   // goc duoi-trai
		PanelSlot->SetAlignment(FVector2D(0.f, 1.f));
		PanelSlot->SetPosition(FVector2D(24.f, -24.f));          // cach le trai/duoi 24 px
		PanelSlot->SetAutoSize(true);
	}

	// Image khong gan texture = hop don sac, to mau bang Color and Opacity.
	UImage* Background = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SwampHudBackground"));
	Background->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	if (UOverlaySlot* BgSlot = Panel->AddChildToOverlay(Background))
	{
		BgSlot->SetHorizontalAlignment(HAlign_Fill);
		BgSlot->SetVerticalAlignment(VAlign_Fill);
	}

	LabelText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SwampHudLabel"));
	LabelText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(8, FontSize)));
	LabelText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 1.f, 1.f, 1.f)));
	LabelText->SetText(FText::FromString(FString(TEXT("Camera: ")) + CachedLabel));
	if (UOverlaySlot* TextSlot = Panel->AddChildToOverlay(LabelText))
	{
		TextSlot->SetPadding(FMargin(16.f, 8.f, 16.f, 8.f));
		TextSlot->SetHorizontalAlignment(HAlign_Left);
		TextSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void USwampViewIndicatorWidget::SetLabel(const FString& InLabel)
{
	if (InLabel == CachedLabel)
	{
		return;
	}
	CachedLabel = InLabel;
	if (LabelText)
	{
		LabelText->SetText(FText::FromString(FString(TEXT("Camera: ")) + CachedLabel));
	}
}

// =========================================================================================
//  ASwampDrone
// =========================================================================================

ASwampDrone::ASwampDrone()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	PrimaryActorTick.TickInterval = 1.f / 25.f;   // Configure() ghi de theo SwampTickHz

	// Khong bao gio tu nhan nguoi choi / AI: khong co duong nao dieu khien SwampDrone bang phim hay tay cam.
	// (Khong override SetupPlayerInputComponent va khong goi EnableInput.)
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	AutoPossessAI = EAutoPossessAI::Disabled;

	FMemory::Memzero(&LatestPacket, sizeof(LatestPacket));

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	FrameComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameComp"));
	FrameComp->SetupAttachment(RootScene);
	FrameComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FrameComp->SetGenerateOverlapEvents(false);

	// Ten "Light_pillar" giong component tren BP_DJINeo2.
	LightPillarComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Light_pillar"));
	LightPillarComp->SetupAttachment(RootScene);
	LightPillarComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LightPillarComp->SetGenerateOverlapEvents(false);
	LightPillarComp->SetCastShadow(false);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootScene);
	SpringArm->bDoCollisionTest = false;
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bInheritPitch = false;
	SpringArm->bInheritRoll = false;
	SpringArm->bInheritYaw = true;
	SpringArm->bEnableCameraLag = false;
	SpringArm->TargetArmLength = 450.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
}

void ASwampDrone::BeginPlay()
{
	Super::BeginPlay();
	ResolveGeoreference();
}

void ASwampDrone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopTelemetry();
	Super::EndPlay(EndPlayReason);
}

FString ASwampDrone::GetLabel() const
{
	return FString::Printf(TEXT("SwampDrone %d"), SwampId);
}

void ASwampDrone::Configure(int32 InId, int32 InPort, const FSwampDroneConfig& InConfig, const FLinearColor& InAutoColor,
	int32 InMaxPacketsPerTick, float InTickHz, ADronePawn* InMainDrone)
{
	SwampId = InId;
	Port = InPort;
	Config = InConfig;
	MaxPacketsPerTick = FMath::Max(1, InMaxPacketsPerTick);
	MainDrone = InMainDrone;
	AppliedLightColor = Config.bAutoLightColor ? InAutoColor : Config.LightColor;

	// Tick thap hon MainDrone (MainDrone chay moi frame).
	SetActorTickInterval(1.f / FMath::Max(1.f, InTickHz));

	ApplyVisualConfig();
	ApplyLightConfig();
	ApplyCameraConfig();
}

void ASwampDrone::ApplyVisualConfig()
{
	UStaticMesh* Frame = Config.FrameMesh.LoadSynchronous();
	if (!Frame)
	{
		UE_LOG(LogSwamp, Warning, TEXT("SwampDrone %d: khong nap duoc FrameMesh '%s'."), SwampId, *Config.FrameMesh.ToString());
	}
	FrameComp->SetStaticMesh(Frame);
	FrameComp->SetRelativeScale3D(FVector(Config.MeshScale));

	// Xoa dong co cu roi tao lai (co the doi mesh/so thu tu bat ky luc nao).
	for (UStaticMeshComponent* Old : MotorComps)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	MotorComps.Reset();

	UStaticMesh* Motor = Config.MotorMesh.LoadSynchronous();
	if (!Motor)
	{
		UE_LOG(LogSwamp, Warning, TEXT("SwampDrone %d: khong nap duoc MotorMesh '%s'."), SwampId, *Config.MotorMesh.ToString());
		return;
	}

	for (int32 i = 0; i < 4; ++i)
	{
		const FName MotorName = MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(),
			*FString::Printf(TEXT("SwampMotor%d"), i + 1));
		UStaticMeshComponent* MotorComp = NewObject<UStaticMeshComponent>(this, MotorName);
		MotorComp->SetStaticMesh(Motor);
		MotorComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MotorComp->SetGenerateOverlapEvents(false);
		if (i >= 2)
		{
			MotorComp->SetRelativeScale3D(FVector(1.f, -1.f, 1.f));
		}
		// Uu tien socket Motor1..Motor4 tren khung; neu khong co thi dung toa do du phong.
		const FName SocketName(*FString::Printf(TEXT("Motor%d"), i + 1));
		const bool bHasSocket = Frame && FrameComp->DoesSocketExist(SocketName);
		MotorComp->SetupAttachment(FrameComp, bHasSocket ? SocketName : NAME_None);
		MotorComp->RegisterComponent();
		AddInstanceComponent(MotorComp);

		if (!bHasSocket && Config.MotorFallbackOffsets.IsValidIndex(i))
		{
			MotorComp->SetRelativeLocation(Config.MotorFallbackOffsets[i]);
		}
		MotorComps.Add(MotorComp);
	}
}

void ASwampDrone::ApplyLightConfig()
{
	if (UStaticMesh* PM = PillarMesh.LoadSynchronous())
	{
		LightPillarComp->SetStaticMesh(PM);
	}
	else
	{
		UE_LOG(LogSwamp, Warning, TEXT("SwampDrone %d: khong nap duoc PillarMesh '%s'."), SwampId, *PillarMesh.ToString());
	}
	if (UMaterialInterface* Mat = PillarMaterial.LoadSynchronous())
	{
		LightPillarComp->SetMaterial(0, Mat);
	}

	LightPillarComp->SetRelativeLocation(PillarRelativeLocation);
	LightPillarComp->SetRelativeScale3D(PillarRelativeScale);
	LightPillarComp->SetVisibility(Config.bShowLightPillar);

	// Material Light_pillar doc Light_Color tu Custom Primitive Data: RGB o [Index..Index+2],
	// Brightness o [Index+3]. Moi SwampDrone co mau rieng ma khong can tao Material Instance moi.
	LightPillarComp->SetCustomPrimitiveDataVector4(LightPrimitiveDataIndex,
		FVector4(AppliedLightColor.R, AppliedLightColor.G, AppliedLightColor.B, Config.LightBrightness));
}

void ASwampDrone::ApplyCameraConfig()
{
	SpringArm->TargetArmLength = FMath::Max(20.f, Config.ViewDistance);
	SpringArm->SocketOffset = FVector(0.f, 0.f, Config.CameraHeight);
	// Cung quy uoc voi MainDrone: yaw tuong doi = 0 => camera nam sau duoi drone.
	SpringArm->SetRelativeRotation(FRotator(Config.CameraPitchDeg, 0.f, 0.f));
}

void ASwampDrone::SetSlotTransform(const FTransform& InSlot)
{
	SlotTransform = InSlot;
	if (!bHasPacket)
	{
		SetActorLocationAndRotation(SlotTransform.GetLocation(), SlotTransform.GetRotation().Rotator());
	}
}

// ---------------------------------------------------------------------------------------
//  UDP: socket khong chan, tu poll trong Tick, toi da MaxPacketsPerTick goi moi tick
// ---------------------------------------------------------------------------------------

void ASwampDrone::StartTelemetry()
{
	StopTelemetry();

	bHasPacket = false;
	bSnapNext = true;
	bLinkAlive = false;
	LastSeq = 0;
	LastPacketTime = 0.0;

	if (Port <= 0)
	{
		return;
	}

	const FIPv4Endpoint Endpoint(FIPv4Address::Any, static_cast<uint16>(Port));
	RecvSocket = FUdpSocketBuilder(FString::Printf(TEXT("SwampDroneRecv%d"), SwampId))
		.AsNonBlocking()
		.AsReusable()
		.BoundToEndpoint(Endpoint)
		.WithReceiveBufferSize(256 * 1024);

	if (!RecvSocket)
	{
		UE_LOG(LogSwamp, Error, TEXT("SwampDrone %d: khong mo duoc UDP socket tren port %d (co the dang bi chiem)."), SwampId, Port);
		return;
	}
	UE_LOG(LogSwamp, Log, TEXT("SwampDrone %d: dang lang nghe UDP tren port %d"), SwampId, Port);
}

void ASwampDrone::StopTelemetry()
{
	if (RecvSocket)
	{
		RecvSocket->Close();
		if (ISocketSubsystem* Subsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			Subsystem->DestroySocket(RecvSocket);
		}
		RecvSocket = nullptr;
	}
}

void ASwampDrone::PollSocket()
{
	if (!RecvSocket)
	{
		return;
	}

	uint8 Buffer[512];
	uint32 Pending = 0;
	int32 Processed = 0;
	bool bGotNew = false;
	FDroneStatePacket Newest;
	FMemory::Memzero(&Newest, sizeof(Newest));

	// Gioi han so goi moi tick: SwampDrone khong bao gio chiem qua nhieu thoi gian CPU cua frame.
	while (Processed < MaxPacketsPerTick && RecvSocket->HasPendingData(Pending))
	{
		int32 BytesRead = 0;
		if (!RecvSocket->Recv(Buffer, sizeof(Buffer), BytesRead) || BytesRead <= 0)
		{
			break;
		}
		++Processed;

		if (BytesRead < static_cast<int32>(sizeof(FDroneStatePacket)))
		{
			continue;
		}
		FDroneStatePacket Packet;
		FMemory::Memcpy(&Packet, Buffer, sizeof(FDroneStatePacket));
		if (Packet.Magic != DRONE_STATE_MAGIC)
		{
			continue;
		}

		// Cung bo loc Seq voi ADronePawn (chap nhan Seq lui > 1000 vi bridge duoc khoi dong lai).
		const bool bNewer = (Packet.Seq > LastSeq) || (LastSeq - Packet.Seq > 1000);
		if ((bHasPacket || bGotNew) && !bNewer)
		{
			continue;
		}
		LastSeq = Packet.Seq;
		Newest = Packet;
		bGotNew = true;
	}

	if (bGotNew)
	{
		LatestPacket = Newest;
		bHasPacket = true;
		LastPacketTime = FPlatformTime::Seconds();
	}
}

// ---------------------------------------------------------------------------------------
//  Ap telemetry len pawn (cung cong thuc voi ADronePawn::ApplyTelemetry)
// ---------------------------------------------------------------------------------------

void ASwampDrone::ResolveGeoreference()
{
	const double Now = FPlatformTime::Seconds();
	if (Georeference || (Now - LastGeoreferenceSearch) < 1.0)
	{
		return;
	}
	LastGeoreferenceSearch = Now;

	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACesiumGeoreference::StaticClass(), Found);
	if (Found.Num() > 0)
	{
		Georeference = Cast<ACesiumGeoreference>(Found[0]);
	}
	else
	{
		UE_LOG(LogSwamp, Warning, TEXT("SwampDrone %d: chua tim thay ACesiumGeoreference trong level."), SwampId);
	}
}

FVector ASwampDrone::GeoToUnreal(double Lon, double Lat, double HeightMeters) const
{
	if (!Georeference)
	{
		return GetActorLocation();
	}
	// Cesium for Unreal 1.24.0 - thu tu tham so (Longitude, Latitude, Height), giong ADronePawn::GeoToUnreal.
	return Georeference->InaccurateTransformLongitudeLatitudeHeightToUnreal(FVector(Lon, Lat, HeightMeters));
}

void ASwampDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PollSocket();
	ApplyTelemetry(DeltaSeconds);
}

void ASwampDrone::ApplyTelemetry(float DeltaSeconds)
{
	if (!bHasPacket)
	{
		bLinkAlive = false;
		return;
	}

	bLinkAlive = (FPlatformTime::Seconds() - LastPacketTime) < LinkTimeoutSeconds;

	if (!Georeference)
	{
		ResolveGeoreference();
		if (!Georeference)
		{
			return;
		}
	}

	const FDroneStatePacket& P = LatestPacket;

	// Cung quy uoc do cao voi ADronePawn: Height = AltMSL - AltitudeOffset.
	const float AltOffset = (Config.bInheritAltitudeOffsetFromMainDrone && MainDrone.IsValid())
		? MainDrone->AltitudeOffset
		: Config.AltitudeOffset;

	const FVector TargetLocation = GeoToUnreal(P.Lon, P.Lat, P.AltMSL - AltOffset);
	const FRotator TargetRotation(P.Pitch, P.Yaw + Config.YawOffsetDeg, P.Roll);

	// Goi dau tien: dat thang (khong truot tu vi tri o ban qua toa do Cesium).
	if (bSnapNext || Config.LocationInterpSpeed <= KINDA_SMALL_NUMBER)
	{
		SetActorLocation(TargetLocation);
	}
	else
	{
		SetActorLocation(FMath::VInterpTo(GetActorLocation(), TargetLocation, DeltaSeconds, Config.LocationInterpSpeed));
	}

	if (bSnapNext || Config.RotationInterpSpeed <= KINDA_SMALL_NUMBER)
	{
		SetActorRotation(TargetRotation);
	}
	else
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetRotation, DeltaSeconds, Config.RotationInterpSpeed));
	}
	bSnapNext = false;

	// Canh quat quay theo PWM tung dong co (giong ADronePawn). Mat lien ket => dung quay.
	if (!bLinkAlive)
	{
		return;
	}
	for (int32 i = 0; i < MotorComps.Num() && i < 4; ++i)
	{
		if (!MotorComps[i])
		{
			continue;
		}
		const float Pwm = static_cast<float>(P.MotorPwm[i]);
		const float Norm = (Pwm < 900.f) ? 0.f
			: FMath::Clamp((Pwm - MotorPwmMin) / FMath::Max(1.f, MotorPwmMax - MotorPwmMin), 0.f, 1.f);
		// Quad X ArduCopter: dong co 1,2 quay CCW, 3,4 quay CW (Yaw duong = cung chieu kim dong ho nhin tu tren).
		const float Dir = (i < 2) ? -1.f : 1.f;
		MotorComps[i]->AddLocalRotation(FRotator(0.f, Dir * Norm * Config.MaxPropSpinDegPerSec * DeltaSeconds, 0.f));
	}
}

// =========================================================================================
//  ASwampManager - khoi tao
// =========================================================================================

ASwampManager::ASwampManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 8 mau khac nhau, de phan biet tren xa.
	LightPalette.Add(FLinearColor(1.00f, 0.15f, 0.15f, 1.f));  // do
	LightPalette.Add(FLinearColor(1.00f, 0.55f, 0.00f, 1.f));  // cam
	LightPalette.Add(FLinearColor(1.00f, 0.95f, 0.10f, 1.f));  // vang
	LightPalette.Add(FLinearColor(0.20f, 1.00f, 0.25f, 1.f));  // xanh la
	LightPalette.Add(FLinearColor(0.10f, 0.95f, 1.00f, 1.f));  // cyan
	LightPalette.Add(FLinearColor(0.20f, 0.40f, 1.00f, 1.f));  // xanh duong
	LightPalette.Add(FLinearColor(0.70f, 0.25f, 1.00f, 1.f));  // tim
	LightPalette.Add(FLinearColor(1.00f, 0.20f, 0.75f, 1.f));  // hong
}

void ASwampManager::BeginPlay()
{
	Super::BeginPlay();

	ResolveReferences();
	EnsureControllerBound();

	if (bSwampEnabled)
	{
		if (Configs.Num() == 0 && InitialDroneCount > 0)
		{
			SetDroneCount(InitialDroneCount);
		}
		SaveAndApply();
	}
	RefreshHud(true);
}

void ASwampManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BoundController)
	{
		if (ObserveInputComponent && bObserveInputPushed)
		{
			BoundController->PopInputComponent(ObserveInputComponent);
		}
		if (KeyInputComponent)
		{
			BoundController->PopInputComponent(KeyInputComponent);
		}
		BoundController = nullptr;
	}
	bObserveInputPushed = false;
	bObserving = false;

	if (ViewIndicator)
	{
		ViewIndicator->RemoveFromParent();
		ViewIndicator = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

APlayerController* ASwampManager::GetLocalPC() const
{
	return UGameplayStatics::GetPlayerController(this, 0);
}

void ASwampManager::ResolveReferences()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!MainDrone)
	{
		MainDrone = Cast<ADronePawn>(UGameplayStatics::GetActorOfClass(World, ADronePawn::StaticClass()));
		if (!MainDrone)
		{
			UE_LOG(LogSwamp, Warning, TEXT("SwampManager: khong tim thay ADronePawn (MainDrone) trong level."));
		}
	}

	// Du phong theo ten lop: BP_SwampBase_C, BP_WorkBench_C (asset /Game/BP_SwampBase, /Game/BP_WorkBench).
	if (!SwampBase || !Workbench)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Candidate = *It;
			if (!Candidate || Candidate == this)
			{
				continue;
			}
			const FString ClassName = Candidate->GetClass()->GetName();
			if (!SwampBase && !SwampBaseClassName.IsEmpty() && ClassName == SwampBaseClassName)
			{
				SwampBase = Candidate;
			}
			else if (!Workbench && !WorkbenchClassName.IsEmpty() && ClassName == WorkbenchClassName)
			{
				Workbench = Candidate;
			}
		}
		if (!SwampBase)
		{
			UE_LOG(LogSwamp, Warning, TEXT("SwampManager: khong tim thay '%s' - se bo tri drone quanh vi tri cua ASwampManager."), *SwampBaseClassName);
		}
		if (!Workbench)
		{
			UE_LOG(LogSwamp, Warning, TEXT("SwampManager: khong tim thay '%s' - IsPilotNearWorkbench() se luon false."), *WorkbenchClassName);
		}
	}
}

void ASwampManager::EnsureControllerBound()
{
	if (BoundController)
	{
		return;
	}
	APlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return;
	}
	BoundController = PC;

	// --- ',' va '.' : doi camera giua cac SwampDrone (uu tien 150, luon lang nghe) ---
	if (!KeyInputComponent)
	{
		KeyInputComponent = NewObject<UInputComponent>(this, UInputComponent::StaticClass(), TEXT("SwampKeyInput"));
		KeyInputComponent->Priority = 150;
		KeyInputComponent->bBlockInput = false;

		FInputKeyBinding& CommaBinding = KeyInputComponent->BindKey(EKeys::Comma, IE_Pressed, this, &ASwampManager::HandleKeyComma);
		CommaBinding.bConsumeInput = true;
		FInputKeyBinding& PeriodBinding = KeyInputComponent->BindKey(EKeys::Period, IE_Pressed, this, &ASwampManager::HandleKeyPeriod);
		PeriodBinding.bConsumeInput = true;
	}
	PC->PushInputComponent(KeyInputComponent);

	// --- Tab / LB: CHI duoc push khi dang quan sat SwampDrone, uu tien cao + an phim de Level Blueprint
	//     (action SwitchControl) khong doi possession sang Pilot. Neu su kien van lot qua (xem ProcessActions)
	//     StopObserving() van ep possess lai MainDrone. ---
	if (!ObserveInputComponent)
	{
		ObserveInputComponent = NewObject<UInputComponent>(this, UInputComponent::StaticClass(), TEXT("SwampObserveInput"));
		ObserveInputComponent->Priority = 1100;
		ObserveInputComponent->bBlockInput = false;

		FInputKeyBinding& TabBinding = ObserveInputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ASwampManager::HandleExitObserve);
		TabBinding.bConsumeInput = true;
		FInputKeyBinding& ShoulderBinding = ObserveInputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &ASwampManager::HandleExitObserve);
		ShoulderBinding.bConsumeInput = true;
	}

	// --- Widget goc duoi-trai ---
	if (bShowViewIndicator && !ViewIndicator)
	{
		ViewIndicator = CreateWidget<USwampViewIndicatorWidget>(PC, USwampViewIndicatorWidget::StaticClass());
		if (ViewIndicator)
		{
			ViewIndicator->AddToViewport(ViewIndicatorZOrder);
			RefreshHud(true);
		}
		else
		{
			UE_LOG(LogSwamp, Warning, TEXT("SwampManager: khong tao duoc USwampViewIndicatorWidget."));
		}
	}
}

bool ASwampManager::IsPilotPawn(const APawn* Pawn) const
{
	if (!Pawn || Pawn->IsA(ADronePawn::StaticClass()) || Pawn->IsA(ASwampDrone::StaticClass()))
	{
		return false;
	}
	if (PilotClassOverride)
	{
		return Pawn->IsA(PilotClassOverride);
	}
	// BP_pilot ke thua ACharacter.
	return Pawn->IsA(ACharacter::StaticClass());
}

bool ASwampManager::IsPilotNearWorkbench() const
{
	APlayerController* PC = GetLocalPC();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Workbench || !IsPilotPawn(Pawn))
	{
		return false;
	}
	FVector Origin = FVector::ZeroVector;
	FVector Extent = FVector::ZeroVector;
	Workbench->GetActorBounds(false, Origin, Extent);
	const float Radius = FMath::Max(Extent.X, Extent.Y) + WorkbenchInteractExtra;
	return FVector::Dist2D(Pawn->GetActorLocation(), Origin) <= Radius;
}

FLinearColor ASwampManager::GetPaletteColorForId(int32 OneBasedId) const
{
	if (LightPalette.Num() == 0)
	{
		return FLinearColor::White;
	}
	return LightPalette[FMath::Max(0, OneBasedId - 1) % LightPalette.Num()];
}

// =========================================================================================
//  Phim va camera
// =========================================================================================

void ASwampManager::HandleKeyComma()
{
	PendingActions.Add(EAction::Prev);
}

void ASwampManager::HandleKeyPeriod()
{
	PendingActions.Add(EAction::Next);
}

void ASwampManager::HandleExitObserve()
{
	PendingActions.Add(EAction::ExitObserve);
}

void ASwampManager::ProcessActions()
{
	if (PendingActions.Num() == 0)
	{
		return;
	}
	TArray<EAction> Local = MoveTemp(PendingActions);
	PendingActions.Reset();

	for (const EAction Action : Local)
	{
		switch (Action)
		{
		case EAction::Prev:
			CycleObserve(-1);
			break;
		case EAction::Next:
			CycleObserve(+1);
			break;
		case EAction::ExitObserve:
			// Quy tac uu tien cua Tab: dang xem SwampDrone thi Tab LUON dua ve MainDrone, bat ke trang thai
			// Tab truoc do. StopObserving() ep possess MainDrone nen du Level Blueprint da kip doi sang Pilot
			// trong cung frame thi ket qua van la MainDrone.
			if (bObserving)
			{
				StopObserving();
			}
			break;
		default:
			break;
		}
	}
}

void ASwampManager::CycleObserve(int32 Direction)
{
	Drones.RemoveAll([](ASwampDrone* D) { return !IsValid(D); });
	if (Drones.Num() == 0)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(SwampPrivate::HintMessageKey, 2.f, FColor::Yellow,
				TEXT("Chua co SwampDrone nao. Dung workbench de bat va tao SwampDrone."));
		}
		return;
	}

	const int32 Step = (Direction >= 0) ? 1 : -1;
	int32 Current = INDEX_NONE;
	if (bObserving && ObservedDrone.IsValid())
	{
		Current = Drones.Find(ObservedDrone.Get());
	}

	int32 NextIndex = 0;
	if (Current == INDEX_NONE)
	{
		NextIndex = (Step > 0) ? 0 : Drones.Num() - 1;
	}
	else
	{
		NextIndex = (Current + Step + Drones.Num()) % Drones.Num();
	}
	StartObserving(Drones[NextIndex]);
}

void ASwampManager::StartObserving(ASwampDrone* Target)
{
	APlayerController* PC = GetLocalPC();
	if (!PC || !IsValid(Target))
	{
		return;
	}
	if (!MainDrone)
	{
		ResolveReferences();
	}

	// MainDrone phai duoc possess de van dieu khien duoc khi dang xem SwampDrone.
	// BP_pilot khong con controller => khong di chuyen / khong nhan input.
	if (MainDrone && PC->GetPawn() != MainDrone)
	{
		PC->Possess(MainDrone);
	}
	PC->SetViewTargetWithBlend(Target, ViewBlendTime);

	ObservedDrone = Target;
	bObserving = true;

	if (ObserveInputComponent && !bObserveInputPushed)
	{
		PC->PushInputComponent(ObserveInputComponent);
		bObserveInputPushed = true;
	}
	RefreshHud(true);
}

void ASwampManager::StopObserving()
{
	APlayerController* PC = GetLocalPC();

	if (PC && ObserveInputComponent && bObserveInputPushed)
	{
		PC->PopInputComponent(ObserveInputComponent);
	}
	bObserveInputPushed = false;
	const bool bWasObserving = bObserving;
	bObserving = false;
	ObservedDrone.Reset();

	if (PC && bWasObserving)
	{
		if (!MainDrone)
		{
			ResolveReferences();
		}
		if (MainDrone)
		{
			if (PC->GetPawn() != MainDrone)
			{
				PC->Possess(MainDrone);
			}
			PC->SetViewTargetWithBlend(MainDrone, ViewBlendTime);
		}
	}
	RefreshHud(true);
}

FString ASwampManager::ComputeViewLabel() const
{
	APlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return FString();
	}

	// Nhan theo VIEW TARGET (camera dang nhin vao ai), khong theo pawn dang possess.
	AActor* ViewTarget = PC->GetViewTarget();
	if (const ASwampDrone* Swamp = Cast<ASwampDrone>(ViewTarget))
	{
		return Swamp->GetLabel();
	}
	if (Cast<ADronePawn>(ViewTarget))
	{
		return TEXT("MainDrone");
	}
	if (const APawn* ViewPawn = Cast<APawn>(ViewTarget))
	{
		if (IsPilotPawn(ViewPawn))
		{
			return TEXT("Pilot");
		}
	}
	// Chua co view target ro rang: dung pawn dang possess.
	const APawn* Possessed = PC->GetPawn();
	if (Cast<ADronePawn>(Possessed))
	{
		return TEXT("MainDrone");
	}
	if (IsPilotPawn(Possessed))
	{
		return TEXT("Pilot");
	}
	return ViewTarget ? ViewTarget->GetName() : FString(TEXT("?"));
}

void ASwampManager::RefreshHud(bool bForce)
{
	if (!ViewIndicator)
	{
		return;
	}
	const FString Label = ComputeViewLabel();
	if (bForce || Label != LastHudLabel)
	{
		LastHudLabel = Label;
		ViewIndicator->SetLabel(Label);
	}
}

void ASwampManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	EnsureControllerBound();
	ProcessActions();

	// SwampDrone dang quan sat bi huy tu ben ngoai => tro ve MainDrone.
	if (bObserving && !ObservedDrone.IsValid())
	{
		StopObserving();
	}

	// Cap nhat nhan HUD ~10 lan/giay la du (doi ngay khi bam phim nho RefreshHud(true) o tren).
	HudTimer += DeltaSeconds;
	if (HudTimer >= 0.1f)
	{
		HudTimer = 0.f;
		RefreshHud(false);
	}
}

// =========================================================================================
//  Danh sach SwampDrone: bo tri, spawn, xoa, danh so lai
// =========================================================================================

FTransform ASwampManager::ComputeSlotTransform(int32 Index0, int32 Count) const
{
	FVector Center = GetActorLocation();
	float Radius = FixedRingRadius;

	if (SwampBase)
	{
		FVector Origin = FVector::ZeroVector;
		FVector Extent = FVector::ZeroVector;
		SwampBase->GetActorBounds(false, Origin, Extent);
		Center = FVector(Origin.X, Origin.Y, Origin.Z + Extent.Z);   // mat tren cua SwampBase
		if (bRingRadiusFromBounds)
		{
			Radius = FMath::Max(10.f, FMath::Max(Extent.X, Extent.Y) * RingRadiusBoundsFactor);
		}
	}

	const float AngleDeg = RingStartAngleDeg + ((Count > 0) ? (360.f * static_cast<float>(Index0) / static_cast<float>(Count)) : 0.f);
	const FRotator Facing(0.f, AngleDeg, 0.f);   // huong ra ngoai vong
	const FVector Location = Center + Facing.Vector() * Radius + FVector(0.f, 0.f, SpawnHeightAboveBase);
	return FTransform(Facing, Location);
}

void ASwampManager::DestroyDroneActor(int32 Index0)
{
	if (!Drones.IsValidIndex(Index0))
	{
		return;
	}
	if (ASwampDrone* Victim = Drones[Index0])
	{
		Victim->StopTelemetry();
		Victim->Destroy();
	}
	Drones.RemoveAt(Index0);
}

void ASwampManager::DestroyAllDroneActors()
{
	for (int32 i = Drones.Num() - 1; i >= 0; --i)
	{
		DestroyDroneActor(i);
	}
	Drones.Reset();
}

void ASwampManager::RenumberAndRebind()
{
	Drones.RemoveAll([](ASwampDrone* D) { return !IsValid(D); });

	// Dong moi socket truoc roi moi mo lai theo so thu tu moi, de khong xung dot cong
	// (vi du drone 3 -> 2 se can cong ma drone 2 cu dang giu).
	for (ASwampDrone* Drone : Drones)
	{
		Drone->StopTelemetry();
	}

	const int32 Count = Drones.Num();
	for (int32 i = 0; i < Count; ++i)
	{
		const FSwampDroneConfig& Cfg = Configs.IsValidIndex(i) ? Configs[i] : DefaultConfig;
		Drones[i]->Configure(i + 1, GetPortForId(i + 1), Cfg, GetPaletteColorForId(i + 1), MaxPacketsPerTick, SwampTickHz, MainDrone);
		Drones[i]->SetSlotTransform(ComputeSlotTransform(i, Count));
	}
	for (ASwampDrone* Drone : Drones)
	{
		Drone->StartTelemetry();
	}
	NotifyChanged();
}

void ASwampManager::NotifyChanged()
{
	OnSwampChanged.Broadcast();
	RefreshHud(true);
}

void ASwampManager::SetSwampEnabled(bool bEnable)
{
	bSwampEnabled = bEnable;
	if (!bEnable)
	{
		if (bObserving)
		{
			StopObserving();
		}
		DestroyAllDroneActors();   // giu nguyen Configs de bat lai se khoi phuc
		NotifyChanged();
	}
	else
	{
		SaveAndApply();
	}
}

void ASwampManager::SetDroneCount(int32 NewCount)
{
	const int32 Count = FMath::Clamp(NewCount, 0, FMath::Max(1, MaxDrones));
	while (Configs.Num() < Count)
	{
		Configs.Add(DefaultConfig);
	}
	if (Configs.Num() > Count)
	{
		Configs.SetNum(Count);
	}
	NotifyChanged();
}

void ASwampManager::DeleteDrone(int32 OneBasedId)
{
	const int32 Index = OneBasedId - 1;
	if (!Configs.IsValidIndex(Index))
	{
		return;
	}

	Drones.RemoveAll([](ASwampDrone* D) { return !IsValid(D); });
	ASwampDrone* Victim = Drones.IsValidIndex(Index) ? Drones[Index] : nullptr;

	// Neu dang xem chinh drone sap xoa: chon drone ke tiep, hoac thoat quan sat neu chi con no.
	const bool bVictimObserved = bObserving && Victim && ObservedDrone.Get() == Victim;
	ASwampDrone* Successor = nullptr;
	if (bVictimObserved && Drones.Num() > 1)
	{
		Successor = Drones[(Index + 1) % Drones.Num()];
	}

	Configs.RemoveAt(Index);
	if (Victim)
	{
		DestroyDroneActor(Index);
	}

	// Danh so lai 1,2,3... va doi cong/mau tuong ung.
	RenumberAndRebind();

	if (bVictimObserved)
	{
		if (Successor && IsValid(Successor))
		{
			StartObserving(Successor);
		}
		else
		{
			StopObserving();
		}
	}
}

void ASwampManager::DeleteAllDrones()
{
	if (bObserving)
	{
		StopObserving();
	}
	DestroyAllDroneActors();
	Configs.Reset();
	NotifyChanged();
}

void ASwampManager::SaveAndApply()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ResolveReferences();

	Drones.RemoveAll([](ASwampDrone* D) { return !IsValid(D); });

	if (!bSwampEnabled)
	{
		if (bObserving)
		{
			StopObserving();
		}
		DestroyAllDroneActors();
		NotifyChanged();
		return;
	}

	if (Configs.Num() > MaxDrones)
	{
		Configs.SetNum(MaxDrones);
	}

	// Bo drone thua (neu dang xem no thi thoat quan sat truoc).
	for (int32 i = Drones.Num() - 1; i >= Configs.Num(); --i)
	{
		if (bObserving && ObservedDrone.Get() == Drones[i])
		{
			StopObserving();
		}
		DestroyDroneActor(i);
	}

	// Dong tat ca socket truoc khi doi cong.
	for (ASwampDrone* Drone : Drones)
	{
		Drone->StopTelemetry();
	}

	// Spawn phan con thieu.
	while (Drones.Num() < Configs.Num())
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Slot = ComputeSlotTransform(Drones.Num(), Configs.Num());
		ASwampDrone* NewDrone = World->SpawnActor<ASwampDrone>(ASwampDrone::StaticClass(), Slot, Params);
		if (!NewDrone)
		{
			UE_LOG(LogSwamp, Error, TEXT("SwampManager: SpawnActor<ASwampDrone> that bai."));
			break;
		}
		Drones.Add(NewDrone);
	}

	// Gan so thu tu / cong / mau / cau hinh roi mo socket.
	RenumberAndRebind();
}
