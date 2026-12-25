// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Xem chu thich dau SwampMenu.h.
//
// SwampMenu.cpp (Turn 2)
//   Phan 1: ASwampPreviewRig, vong doi ASwampMenu, phim F, danh sach mesh, Save/Delete, anh xem truoc.
//   Phan 2: giao dien Slate (header, trang tong quan, trang tung drone, o chon mesh, khung anh xem truoc).
// ========================================================================================

#include "SwampMenu.h"

#include "AssetRegistryModule.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "IAssetRegistry.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Modules/ModuleManager.h"
#include "Misc/Paths.h"
#include "PixelFormat.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogSwampMenu, Log, All);

namespace SwampMenuPrivate
{
	constexpr float LabelWidth = 250.f;

	/** Font mac dinh cua UE4 (Roboto) o co chu cho truoc. */
	static FSlateFontInfo Font(int32 Size, const char* Typeface = "Regular")
	{
		return FCoreStyle::GetDefaultFontStyle(FName(Typeface), Size);
	}

	static FText Txt(const TCHAR* Text)
	{
		return FText::FromString(FString(Text));
	}
}

// =========================================================================================
//  ASwampPreviewRig
// =========================================================================================

ASwampPreviewRig::ASwampPreviewRig()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	PreviewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PreviewMesh"));
	PreviewMesh->SetupAttachment(Root);
	PreviewMesh->SetMobility(EComponentMobility::Movable);
	PreviewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PreviewMesh->SetCastShadow(false);

	// Chup theo yeu cau (khong chup moi frame / khi di chuyen) => khong ton chi phi render lien tuc.
	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->FOVAngle = 35.f;

	KeyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(Root);
	KeyLight->SetMobility(EComponentMobility::Movable);
	KeyLight->SetCastShadows(false);

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(Root);
	FillLight->SetMobility(EComponentMobility::Movable);
	FillLight->SetCastShadows(false);
	FillLight->SetLightColor(FLinearColor(0.75f, 0.85f, 1.f, 1.f));
}

void ASwampPreviewRig::BeginPlay()
{
	Super::BeginPlay();
	// Chi mesh xem truoc xuat hien trong anh (khong ve Cesium / drone that / bau troi...).
	Capture->ShowOnlyComponent(PreviewMesh);
}

void ASwampPreviewRig::Configure(bool bInUnlit, float InExposureBias)
{
	Capture->ShowFlags.SetLighting(!bInUnlit);

	// Exposure thu cong: canh nay tung anh chup rieng le nen auto-exposure (can thoi gian thich nghi) cho
	// ket qua khong on dinh. Chinh PreviewExposureBias tren ASwampMenu neu anh qua sang/toi.
	Capture->PostProcessBlendWeight = 1.f;
	Capture->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Capture->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Capture->PostProcessSettings.bOverride_AutoExposureBias = true;
	Capture->PostProcessSettings.AutoExposureBias = InExposureBias;
}

bool ASwampPreviewRig::CaptureMesh(UStaticMesh* Mesh, UTextureRenderTarget2D* Target)
{
	if (!Target || !Capture || !PreviewMesh)
	{
		return false;
	}
	if (!Mesh)
	{
		UKismetRenderingLibrary::ClearRenderTarget2D(this, Target, Target->ClearColor);
		return false;
	}

	PreviewMesh->SetStaticMesh(Mesh);
	PreviewMesh->SetRelativeLocation(FVector::ZeroVector);
	PreviewMesh->SetRelativeRotation(FRotator::ZeroRotator);

	// Dat may quay + den theo kich thuoc mesh de moi mesh (khung to, dong co nho) deu vua khung hinh.
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float Radius = FMath::Max(Bounds.SphereRadius, 1.f);
	const FVector Center = GetActorLocation() + Bounds.Origin;

	const FVector ViewDir = FVector(1.f, -1.f, 0.7f).GetSafeNormal();
	const float HalfFov = FMath::DegreesToRadians(Capture->FOVAngle * 0.5f);
	const float Distance = (Radius / FMath::Tan(HalfFov)) * 1.25f;
	const FVector CameraLocation = Center + ViewDir * Distance;
	Capture->SetWorldLocationAndRotation(CameraLocation, (Center - CameraLocation).Rotation());

	// Cuong do den ti le voi binh phuong khoang cach de do sang khong doi theo kich thuoc mesh.
	const float LightDistance = Radius * 3.f;
	const float IntensityScale = FMath::Square(LightDistance / 150.f);
	KeyLight->SetWorldLocation(Center + FVector(1.f, -1.f, 1.2f).GetSafeNormal() * LightDistance);
	KeyLight->SetAttenuationRadius(LightDistance * 4.f);
	KeyLight->SetIntensity(5000.f * IntensityScale);
	FillLight->SetWorldLocation(Center + FVector(-1.f, 0.6f, 0.4f).GetSafeNormal() * LightDistance);
	FillLight->SetAttenuationRadius(LightDistance * 4.f);
	FillLight->SetIntensity(2000.f * IntensityScale);

	// Day het cap nhat mesh/den/camera len render thread TRUOC khi chup, neu khong anh se cham 1 buoc.
	if (UWorld* World = GetWorld())
	{
		World->SendAllEndOfFrameUpdates();
	}

	Capture->TextureTarget = Target;
	Capture->CaptureScene();
	return true;
}

// =========================================================================================
//  ASwampMenu - khoi tao
// =========================================================================================

ASwampMenu::ASwampMenu()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	FrameMeshSearchPath = TEXT("/Game/DroneMesh/droneframe");
	MotorMeshSearchPath = TEXT("/Game/DroneMesh/dronemotor");
}

APlayerController* ASwampMenu::GetLocalPC() const
{
	return UGameplayStatics::GetPlayerController(this, 0);
}

void ASwampMenu::BeginPlay()
{
	Super::BeginPlay();

	if (!Manager)
	{
		Manager = Cast<ASwampManager>(UGameplayStatics::GetActorOfClass(GetWorld(), ASwampManager::StaticClass()));
	}
	if (!Manager)
	{
		UE_LOG(LogSwampMenu, Warning, TEXT("SwampMenu: khong tim thay ASwampManager - hay dat 1 actor ASwampManager trong level."));
	}

	RefreshMeshOptions();
	CreatePreviewResources();
	BindInput();
}

void ASwampMenu::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bMenuOpen)
	{
		CloseMenu();
	}
	if (BoundController && KeyInputComponent)
	{
		BoundController->PopInputComponent(KeyInputComponent);
	}
	BoundController = nullptr;

	if (IsValid(Rig))
	{
		Rig->Destroy();
	}
	Rig = nullptr;
	Super::EndPlay(EndPlayReason);
}

void ASwampMenu::BindInput()
{
	APlayerController* PC = GetLocalPC();
	if (!PC || BoundController)
	{
		return;
	}
	BoundController = PC;

	KeyInputComponent = NewObject<UInputComponent>(this, UInputComponent::StaticClass(), TEXT("SwampMenuKeyInput"));
	KeyInputComponent->Priority = 150;
	KeyInputComponent->bBlockInput = false;

	// F khong bi "an": ADronePawn (khi lai drone) va ABridgeMode (gan StartBase) cung dung F.
	FInputKeyBinding& FBinding = KeyInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ASwampMenu::HandleKeyF);
	FBinding.bConsumeInput = false;
	PC->PushInputComponent(KeyInputComponent);
}

void ASwampMenu::HandleKeyF()
{
	APlayerController* PC = GetLocalPC();
	if (PC && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl)))
	{
		return; // Ctrl+F la action "FInDrone" (bat/tat cot sang drone)
	}
	bPendingToggle = true;   // xu ly o Tick de khong thay doi input mode ngay trong luc xu ly input
}

void ASwampMenu::CreatePreviewResources()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	auto MakeTarget = [this]() -> UTextureRenderTarget2D*
		{
			UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
			RT->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
			RT->ClearColor = FLinearColor(0.04f, 0.05f, 0.08f, 1.f);
			RT->bAutoGenerateMips = false;
			RT->bForceLinearGamma = false;
			RT->Filter = TextureFilter::TF_Bilinear;
			RT->InitAutoFormat(PreviewResolution, PreviewResolution);
			RT->UpdateResourceImmediate(true);
			return RT;
		};
	FrameRT = MakeTarget();
	MotorRT = MakeTarget();

	const FVector2D DisplaySize(PreviewDisplaySize, PreviewDisplaySize);
	FrameBrush.SetResourceObject(FrameRT);
	FrameBrush.ImageSize = DisplaySize;
	FrameBrush.DrawAs = ESlateBrushDrawType::Image;
	MotorBrush.SetResourceObject(MotorRT);
	MotorBrush.ImageSize = DisplaySize;
	MotorBrush.DrawAs = ESlateBrushDrawType::Image;

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Rig = World->SpawnActor<ASwampPreviewRig>(ASwampPreviewRig::StaticClass(), PreviewRigLocation, FRotator::ZeroRotator, Params);
	if (Rig)
	{
		Rig->Configure(bPreviewUnlit, PreviewExposureBias);
	}
	else
	{
		UE_LOG(LogSwampMenu, Warning, TEXT("SwampMenu: khong tao duoc ASwampPreviewRig - anh xem truoc se hien chu thay the."));
	}
}

// =========================================================================================
//  Danh sach mesh (Asset Registry)
// =========================================================================================

void ASwampMenu::RefreshMeshOptions()
{
	FAssetRegistryModule& RegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& Registry = RegistryModule.Get();

	auto PopulateOptions = [&Registry](const FString& SearchPath, TArray<TSharedPtr<FSwampMeshOption>>& OutOptions)
		{
			OutOptions.Reset();

			FARFilter Filter;
			Filter.ClassNames.Add(UStaticMesh::StaticClass()->GetFName());
			Filter.PackagePaths.Add(FName(*SearchPath));
			Filter.bRecursivePaths = true;

			TArray<FAssetData> Assets;
			Registry.GetAssets(Filter, Assets);
			Assets.Sort([](const FAssetData& A, const FAssetData& B)
				{
					return A.AssetName.ToString() < B.AssetName.ToString();
				});

			for (const FAssetData& Asset : Assets)
			{
				TSharedPtr<FSwampMeshOption> Option = MakeShared<FSwampMeshOption>();
				Option->Name = Asset.AssetName.ToString();
				Option->Path = FSoftObjectPath(Asset.ObjectPath.ToString());
				OutOptions.Add(Option);
			}
		};

	PopulateOptions(FrameMeshSearchPath, FrameMeshOptions);
	PopulateOptions(MotorMeshSearchPath, MotorMeshOptions);

	// Giu lai 2 mesh mac dinh trong dung danh sach tuong ung.
	FindOrAddOption(FSwampDroneConfig().FrameMesh, true);
	FindOrAddOption(FSwampDroneConfig().MotorMesh, false);
}

TSharedPtr<FSwampMeshOption> ASwampMenu::FindOrAddOption(const TSoftObjectPtr<UStaticMesh>& Mesh, bool bFrame)
{
	TArray<TSharedPtr<FSwampMeshOption>>& TargetOptions = bFrame ? FrameMeshOptions : MotorMeshOptions;
	const FString Wanted = Mesh.ToSoftObjectPath().ToString();

	for (const TSharedPtr<FSwampMeshOption>& Option : TargetOptions)
	{
		if (Option.IsValid() && Option->Path.ToString() == Wanted)
		{
			return Option;
		}
	}

	TSharedPtr<FSwampMeshOption> Added = MakeShared<FSwampMeshOption>();
	Added->Path = Mesh.ToSoftObjectPath();
	Added->Name = Wanted.IsEmpty() ? FString(TEXT("(none)")) : FPaths::GetBaseFilename(Wanted);
	TargetOptions.Add(Added);
	return Added;
}

// =========================================================================================
//  Mo / dong menu
// =========================================================================================

void ASwampMenu::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!BoundController)
	{
		BindInput();
	}

	if (bPendingToggle)
	{
		bPendingToggle = false;
		if (bMenuOpen)
		{
			CloseMenu();
		}
		else if (Manager && Manager->IsPilotNearWorkbench())
		{
			OpenMenu();
		}
		else if (Manager && !Manager->Workbench && !bWorkbenchWarned)
		{
			bWorkbenchWarned = true;
			UE_LOG(LogSwampMenu, Warning, TEXT("SwampMenu: ASwampManager khong co Workbench (BP_WorkBench_C) - khong the mo menu bang F."));
		}
	}

	if (bMenuOpen)
	{
		// Pilot roi workbench hoac doi sang drone (Tab) => dong menu.
		if (bAutoCloseWhenAway && (!Manager || !Manager->IsPilotNearWorkbench()))
		{
			CloseMenu();
			return;
		}

		// Texture cua mesh (streaming) co the chua san sang o lan chup dau: chup lai 1 lan sau ~0.4 s.
		if (RecaptureTimer > 0.f)
		{
			RecaptureTimer -= DeltaSeconds;
			if (RecaptureTimer <= 0.f && PageIndex > 0)
			{
				UpdatePreview(true, PageIndex - 1);
				UpdatePreview(false, PageIndex - 1);
				RecaptureTimer = 0.f;
			}
		}
	}
}

void ASwampMenu::ToggleMenu()
{
	if (bMenuOpen)
	{
		CloseMenu();
	}
	else
	{
		OpenMenu();
	}
}

void ASwampMenu::ApplyOpenInputMode(APlayerController* PC)
{
	bPrevShowCursor = PC->bShowMouseCursor;
	PC->bShowMouseCursor = true;

	// GameAndUI, khong khoa chuot, tieu diem de o viewport (khong dat widget focus) => phim Tab / F van toi game.
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);

	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	bIgnoreInputApplied = true;
}

void ASwampMenu::RestoreInputMode()
{
	APlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return;
	}
	PC->SetInputMode(FInputModeGameOnly());
	PC->bShowMouseCursor = bPrevShowCursor;
	if (bIgnoreInputApplied)
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		bIgnoreInputApplied = false;
	}
}

void ASwampMenu::OpenMenu()
{
	if (bMenuOpen || !Manager || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	APlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return;
	}

	// Ban lam viec = ban sao cau hinh hien tai cua manager; chi ghi lai khi bam Save.
	bWorkingEnabled = Manager->IsSwampEnabled();
	WorkingConfigs = Manager->GetConfigsMutable();
	PageIndex = 0;
	StatusText = FText::GetEmpty();
	bFrameHasMesh = false;
	bMotorHasMesh = false;

	RefreshMeshOptions();
	RootWidget = BuildRoot();
	RebuildContent();
	GEngine->GameViewport->AddViewportWidgetContent(RootWidget.ToSharedRef(), MenuZOrder);

	ApplyOpenInputMode(PC);
	bMenuOpen = true;
}

void ASwampMenu::CloseMenu()
{
	if (!bMenuOpen)
	{
		return;
	}
	bMenuOpen = false;

	if (GEngine && GEngine->GameViewport && RootWidget.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
	}
	RootWidget.Reset();
	ContentBox.Reset();
	RestoreInputMode();
}

// =========================================================================================
//  Thao tac
// =========================================================================================

int32 ASwampMenu::GetPageCount() const
{
	return 1 + WorkingConfigs.Num();
}

void ASwampMenu::GoToPage(int32 NewPage)
{
	PageIndex = FMath::Clamp(NewPage, 0, GetPageCount() - 1);
	RebuildContent();
}

void ASwampMenu::SetWorkingCount(int32 NewCount)
{
	if (!Manager)
	{
		return;
	}
	const int32 Count = FMath::Clamp(NewCount, 0, FMath::Max(1, Manager->MaxDrones));
	while (WorkingConfigs.Num() < Count)
	{
		WorkingConfigs.Add(Manager->DefaultConfig);
	}
	if (WorkingConfigs.Num() > Count)
	{
		WorkingConfigs.SetNum(Count);
	}
	PageIndex = FMath::Clamp(PageIndex, 0, GetPageCount() - 1);
}

void ASwampMenu::DoSave()
{
	if (!Manager)
	{
		return;
	}
	Manager->bSwampEnabled = bWorkingEnabled;
	Manager->GetConfigsMutable() = WorkingConfigs;
	Manager->SaveAndApply();

	// Dong bo lai: manager co the da cat bot (MaxDrones) hoac sua gia tri.
	WorkingConfigs = Manager->GetConfigsMutable();
	StatusText = FText::FromString(FString::Printf(TEXT("Saved. %d SwampDrone(s) %s."),
		Manager->GetDrones().Num(), bWorkingEnabled ? TEXT("active") : TEXT("(disabled)")));
	PageIndex = FMath::Clamp(PageIndex, 0, GetPageCount() - 1);
	RebuildContent();
}

void ASwampMenu::DoDeleteOne(int32 OneBasedId)
{
	if (!Manager)
	{
		return;
	}
	// Manager xoa actor, xoa cau hinh, danh so lai 1,2,3... va doi cong tuong ung.
	Manager->DeleteDrone(OneBasedId);
	if (WorkingConfigs.IsValidIndex(OneBasedId - 1))
	{
		WorkingConfigs.RemoveAt(OneBasedId - 1);   // giu nguyen cac chinh sua chua luu cua drone khac
	}
	StatusText = FText::FromString(FString::Printf(TEXT("SwampDrone %d deleted; remaining drones renumbered."), OneBasedId));
	PageIndex = FMath::Clamp(PageIndex, 0, GetPageCount() - 1);
	RebuildContent();
}

void ASwampMenu::DoDeleteAll()
{
	if (!Manager)
	{
		return;
	}
	Manager->DeleteAllDrones();
	WorkingConfigs.Reset();
	StatusText = FText::FromString(TEXT("All SwampDrones deleted."));
	PageIndex = 0;
	RebuildContent();
}

void ASwampMenu::UpdatePreview(bool bFrame, int32 DroneIndex)
{
	if (!WorkingConfigs.IsValidIndex(DroneIndex))
	{
		return;
	}
	const FSwampDroneConfig& Config = WorkingConfigs[DroneIndex];
	const TSoftObjectPtr<UStaticMesh>& Soft = bFrame ? Config.FrameMesh : Config.MotorMesh;
	UStaticMesh* Mesh = Soft.IsNull() ? nullptr : Soft.LoadSynchronous();

	// Khong co Rig / mesh null => bHasMesh = false => khung hien chu thay the "No preview".
	const bool bCaptured = Rig && Rig->CaptureMesh(Mesh, bFrame ? FrameRT : MotorRT);
	(bFrame ? bFrameHasMesh : bMotorHasMesh) = bCaptured;

	RecaptureTimer = 0.4f;
}

// =========================================================================================
//  Giao dien Slate (style mac dinh cua UE4, khong dung Blueprint)
// =========================================================================================

TSharedRef<SWidget> ASwampMenu::BuildRoot()
{
	using namespace SwampMenuPrivate;

	TSharedRef<SBox> Box = SNew(SBox);
	ContentBox = Box;

	return SNew(SDPIScaler)
		.DPIScale_Lambda([this]() { return MenuUIScale; })
		[
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(MenuSize.X)
				.HeightOverride(MenuSize.Y)
				[
					SNew(SBorder)
					.Padding(12.f)
					.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
					.BorderBackgroundColor(FLinearColor(0.16f, 0.16f, 0.18f, 0.97f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							BuildHeader()
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
						[
							SNew(SBox).HeightOverride(2.f)
							[
								SNew(SBorder)
								.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
								.BorderBackgroundColor(FLinearColor(0.45f, 0.45f, 0.5f, 1.f))
							]
						]
						+ SVerticalBox::Slot().FillHeight(1.f)
						[
							Box
						]
					]
				]
			]
		];
}

TSharedRef<SWidget> ASwampMenu::BuildHeader()
{
	using namespace SwampMenuPrivate;

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
		[
			SNew(SButton)
			.IsEnabled_Lambda([this]() { return PageIndex > 0; })
			.OnClicked_Lambda([this]() { GoToPage(PageIndex - 1); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Txt(TEXT("< Prev"))).Font(Font(14))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Justification(ETextJustify::Center)
			.Font(Font(16, "Bold"))
			.Text_Lambda([this]()
			{
				if (PageIndex == 0)
				{
					return FText::FromString(FString::Printf(TEXT("Page 1 / %d   -   Overview"), GetPageCount()));
				}
				return FText::FromString(FString::Printf(TEXT("Page %d / %d   -   SwampDrone %d"), PageIndex + 1, GetPageCount(), PageIndex));
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			SNew(SButton)
			.IsEnabled_Lambda([this]() { return PageIndex < GetPageCount() - 1; })
			.OnClicked_Lambda([this]() { GoToPage(PageIndex + 1); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Txt(TEXT("Next >"))).Font(Font(14))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(24.f, 0.f, 0.f, 0.f)
		[
			SNew(SButton)
			// Dong o Tick ke tiep (khong huy widget ngay trong luc dang xu ly click cua chinh no).
			.OnClicked_Lambda([this]() { bPendingToggle = true; return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Txt(TEXT("Close (F)"))).Font(Font(14))
			]
		];
}

void ASwampMenu::RebuildContent()
{
	if (!ContentBox.IsValid())
	{
		return;
	}
	PageIndex = FMath::Clamp(PageIndex, 0, GetPageCount() - 1);

	if (PageIndex == 0)
	{
		ContentBox->SetContent(BuildOverviewPage());
	}
	else
	{
		ContentBox->SetContent(BuildDronePage(PageIndex - 1));
		// Chup anh xem truoc cua khung va dong co dang chon (chi khi vao trang hoac doi lua chon).
		UpdatePreview(true, PageIndex - 1);
		UpdatePreview(false, PageIndex - 1);
	}
}

// ---------------------------------------------------------------------------------------
//  Trang 1: tong quan
// ---------------------------------------------------------------------------------------

TSharedRef<SWidget> ASwampMenu::BuildOverviewPage()
{
	using namespace SwampMenuPrivate;

	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);

	if (!Manager)
	{
		List->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(Txt(TEXT("No ASwampManager found in the level."))).Font(Font(14))
		];
		TSharedRef<SWidget> Empty = SNew(SScrollBox) + SScrollBox::Slot()[ List ];
		return Empty;
	}

	// --- Bat / tat ---
	List->AddSlot().AutoHeight().Padding(0.f, 4.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(LabelWidth)
			[
				SNew(STextBlock).Text(Txt(TEXT("SwampDrones"))).Font(Font(14))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([this]() { return bWorkingEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bWorkingEnabled = (State == ECheckBoxState::Checked); })
			[
				SNew(STextBlock)
				.Font(Font(14))
				.Text_Lambda([this]() { return Txt(bWorkingEnabled ? TEXT(" On") : TEXT(" Off")); })
			]
		]
	];

	// --- So luong N ---
	const int32 MaxCount = FMath::Max(1, Manager->MaxDrones);
	List->AddSlot().AutoHeight().Padding(0.f, 4.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(LabelWidth)
			[
				SNew(STextBlock).Text(Txt(TEXT("Number of SwampDrones (N)"))).Font(Font(14))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(140.f)
			[
				SNew(SSpinBox<int32>)
				.MinValue(0)
				.MaxValue(MaxCount)
				.MinSliderValue(0)
				.MaxSliderValue(MaxCount)
				.Font(Font(14))
				.ClearKeyboardFocusOnCommit(true)
				.Value_Lambda([this]() { return WorkingConfigs.Num(); })
				.OnValueChanged_Lambda([this](int32 Value) { SetWorkingCount(Value); })
				.OnValueCommitted_Lambda([this](int32 Value, ETextCommit::Type) { SetWorkingCount(Value); })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
		[
			SNew(STextBlock)
			.Font(Font(12))
			.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("(max %d, pages 2..%d configure each drone)"), Manager ? Manager->MaxDrones : 0, GetPageCount())); })
		]
	];

	// --- Danh sach drone dang ton tai + nut Xoa ---
	List->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
	[
		SNew(STextBlock).Text(Txt(TEXT("Existing SwampDrones"))).Font(Font(15, "Bold"))
	];

	int32 ShownCount = 0;
	for (ASwampDrone* Drone : Manager->GetDrones())
	{
		if (!IsValid(Drone))
		{
			continue;
		}
		++ShownCount;
		const int32 Id = Drone->GetSwampId();
		const FString RowText = FString::Printf(TEXT("SwampDrone %d    (UDP port %d)"), Id, Drone->GetPort());
		List->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(LabelWidth + 100.f)
				[
					SNew(STextBlock).Text(FText::FromString(RowText)).Font(Font(14))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.OnClicked_Lambda([this, Id]() { DoDeleteOne(Id); return FReply::Handled(); })
				[
					SNew(STextBlock).Text(Txt(TEXT("Delete"))).Font(Font(13))
				]
			]
		];
	}
	if (ShownCount == 0)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(STextBlock).Text(Txt(TEXT("(none spawned yet - set N, then Save)"))).Font(Font(13))
		];
	}

	// --- Xoa het + Save ---
	List->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
		[
			SNew(SButton)
			.OnClicked_Lambda([this]() { DoDeleteAll(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Txt(TEXT("Delete all SwampDrones"))).Font(Font(14))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton)
			.OnClicked_Lambda([this]() { DoSave(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Txt(TEXT("  Save  "))).Font(Font(15, "Bold"))
			]
		]
	];

	List->AddSlot().AutoHeight().Padding(0.f, 8.f)
	[
		SNew(STextBlock)
		.Font(Font(13))
		.Text_Lambda([this]() { return StatusText; })
	];

	List->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
	[
		SNew(STextBlock)
		.AutoWrapText(true)
		.Font(Font(12))
		.Text(Txt(TEXT("Save applies all pages: spawns / updates the drones around BP_SwampBase and assigns UDP ports and light colours. "
			"Deleting a drone renumbers the rest (1, 2, 3 ...) and their ports. Start one bridge per drone with --unreal 127.0.0.1:<port>.")))
	];

	TSharedRef<SWidget> Page = SNew(SScrollBox) + SScrollBox::Slot()[ List ];
	return Page;
}

// ---------------------------------------------------------------------------------------
//  Trang 2..N+1: cau hinh tung drone
// ---------------------------------------------------------------------------------------

TSharedRef<SWidget> ASwampMenu::MakePreviewPanel(bool bFrame)
{
	using namespace SwampMenuPrivate;

	const FSlateBrush* Brush = bFrame ? &FrameBrush : &MotorBrush;
	const bool* bHasMesh = bFrame ? &bFrameHasMesh : &bMotorHasMesh;   // thanh vien cua actor: dia chi on dinh
	const TCHAR* Title = bFrame ? TEXT("Frame preview") : TEXT("Motor preview");

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 3.f)
		[
			SNew(STextBlock).Text(Txt(Title)).Font(Font(13, "Bold"))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox)
			.WidthOverride(PreviewDisplaySize)
			.HeightOverride(PreviewDisplaySize)
			[
				SNew(SBorder)
				.Padding(0.f)
				.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
				.BorderBackgroundColor(FLinearColor(0.04f, 0.05f, 0.07f, 1.f))
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SImage)
						.Image(Brush)
						.Visibility_Lambda([bHasMesh]() { return *bHasMesh ? EVisibility::Visible : EVisibility::Hidden; })
					]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						// Chu thay the khi chua chon mesh / khong nap duoc mesh / khong co phong chup.
						SNew(STextBlock)
						.Font(Font(13))
						.Text(Txt(TEXT("No preview")))
						.Visibility_Lambda([bHasMesh]() { return *bHasMesh ? EVisibility::Hidden : EVisibility::Visible; })
					]
				]
			]
		];
}

TSharedRef<SWidget> ASwampMenu::MakeMeshCombo(bool bFrame, int32 Index)
{
	using namespace SwampMenuPrivate;

	TSharedPtr<FSwampMeshOption> Initial;
	if (WorkingConfigs.IsValidIndex(Index))
	{
		Initial = FindOrAddOption(bFrame ? WorkingConfigs[Index].FrameMesh : WorkingConfigs[Index].MotorMesh, bFrame);
	}
	TArray<TSharedPtr<FSwampMeshOption>>* Options = bFrame ? &FrameMeshOptions : &MotorMeshOptions;
	return SNew(SComboBox<TSharedPtr<FSwampMeshOption>>)
		.OptionsSource(Options)
		.InitiallySelectedItem(Initial)
		.OnGenerateWidget_Lambda([](TSharedPtr<FSwampMeshOption> Option) -> TSharedRef<SWidget>
		{
			return SNew(STextBlock)
				.Font(Font(13))
				.Text(FText::FromString(Option.IsValid() ? Option->Name : FString(TEXT("?"))));
		})
		.OnSelectionChanged_Lambda([this, bFrame, Index](TSharedPtr<FSwampMeshOption> Option, ESelectInfo::Type)
		{
			if (!Option.IsValid() || !WorkingConfigs.IsValidIndex(Index))
			{
				return;
			}
			FSwampDroneConfig& Config = WorkingConfigs[Index];
			(bFrame ? Config.FrameMesh : Config.MotorMesh) = TSoftObjectPtr<UStaticMesh>(Option->Path);
			UpdatePreview(bFrame, Index);   // anh xem truoc cap nhat ngay khi doi lua chon
		})
		[
			SNew(STextBlock)
			.Font(Font(13))
			.Text_Lambda([this, bFrame, Index]()
			{
				if (!WorkingConfigs.IsValidIndex(Index))
				{
					return FText::GetEmpty();
				}
				const TSharedPtr<FSwampMeshOption> Current = FindOrAddOption(bFrame ? WorkingConfigs[Index].FrameMesh : WorkingConfigs[Index].MotorMesh, bFrame);
				return FText::FromString(Current.IsValid() ? Current->Name : FString());
			})
		];
}

TSharedRef<SWidget> ASwampMenu::BuildDronePage(int32 Index)
{
	using namespace SwampMenuPrivate;

	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);

	auto Cfg = [this, Index]() -> FSwampDroneConfig*
	{
		return WorkingConfigs.IsValidIndex(Index) ? &WorkingConfigs[Index] : nullptr;
	};

	// Mot dong "nhan | dieu khien".
	auto AddRow = [&Rows](const TCHAR* Label, TSharedRef<SWidget> Control)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(LabelWidth)
				[
					SNew(STextBlock).Text(Txt(Label)).Font(Font(13))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				Control
			]
		];
	};

	// O so (float) voi getter/setter; Enabled = nullptr nghia la luon bat.
	auto MakeSpin = [](TFunction<float()> Get, TFunction<void(float)> Set, float Min, float Max, float Delta, TFunction<bool()> Enabled) -> TSharedRef<SWidget>
	{
		TSharedRef<SWidget> Spin = SNew(SSpinBox<float>)
			.MinValue(Min)
			.MaxValue(Max)
			.MinSliderValue(Min)
			.MaxSliderValue(Max)
			.Delta(Delta)
			.Font(Font(13))
			.ClearKeyboardFocusOnCommit(true)
			.Value_Lambda([Get]() { return Get(); })
			.OnValueChanged_Lambda([Set](float Value) { Set(Value); })
			.OnValueCommitted_Lambda([Set](float Value, ETextCommit::Type) { Set(Value); });
		if (!Enabled)
		{
			return Spin;
		}
		TSharedRef<SWidget> Gated = SNew(SBox).IsEnabled_Lambda([Enabled]() { return Enabled(); })[ Spin ];
		return Gated;
	};

	auto AddFloat = [&](const TCHAR* Label, float FSwampDroneConfig::* Member, float Min, float Max, float Delta, TFunction<bool()> Enabled)
	{
		AddRow(Label, MakeSpin(
			[Cfg, Member]() { const FSwampDroneConfig* C = Cfg(); return C ? C->*Member : 0.f; },
			[Cfg, Member](float Value) { if (FSwampDroneConfig* C = Cfg()) { C->*Member = Value; } },
			Min, Max, Delta, Enabled));
	};

	auto AddBool = [&](const TCHAR* Label, bool FSwampDroneConfig::* Member)
	{
		TSharedRef<SWidget> Check = SNew(SCheckBox)
			.IsChecked_Lambda([Cfg, Member]() { const FSwampDroneConfig* C = Cfg(); return (C && C->*Member) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Cfg, Member](ECheckBoxState State) { if (FSwampDroneConfig* C = Cfg()) { C->*Member = (State == ECheckBoxState::Checked); } });
		AddRow(Label, Check);
	};

	// Dieu kien kich hoat cac o phu thuoc.
	TFunction<bool()> NotInherit = [Cfg]() { const FSwampDroneConfig* C = Cfg(); return C && !C->bInheritAltitudeOffsetFromMainDrone; };
	TFunction<bool()> ManualColor = [Cfg]() { const FSwampDroneConfig* C = Cfg(); return C && !C->bAutoLightColor; };

	// --- thong tin chi doc ---
	AddRow(TEXT("UDP port"), SNew(STextBlock).Font(Font(13)).Text_Lambda([this, Index]()
	{
		return FText::FromString(FString::Printf(TEXT("%d   (bridge: --unreal 127.0.0.1:%d)"),
			Manager ? Manager->GetPortForId(Index + 1) : 0, Manager ? Manager->GetPortForId(Index + 1) : 0));
	}));

	// --- mesh ---
	AddRow(TEXT("Frame mesh"), MakeMeshCombo(true, Index));
	AddRow(TEXT("Motor mesh"), MakeMeshCombo(false, Index));
	AddFloat(TEXT("Mesh scale"), &FSwampDroneConfig::MeshScale, 0.01f, 20.f, 0.01f, nullptr);

	// --- camera ---
	AddFloat(TEXT("Camera view distance (cm)"), &FSwampDroneConfig::ViewDistance, 20.f, 5000.f, 5.f, nullptr);
	AddFloat(TEXT("Camera height (cm)"), &FSwampDroneConfig::CameraHeight, -500.f, 2000.f, 1.f, nullptr);
	AddFloat(TEXT("Camera pitch (deg)"), &FSwampDroneConfig::CameraPitchDeg, -89.f, 89.f, 0.5f, nullptr);

	// --- noi suy / huong / do cao (giong MainDrone) ---
	AddFloat(TEXT("Location interp speed"), &FSwampDroneConfig::LocationInterpSpeed, 0.f, 60.f, 0.5f, nullptr);
	AddFloat(TEXT("Rotation interp speed"), &FSwampDroneConfig::RotationInterpSpeed, 0.f, 60.f, 0.5f, nullptr);
	AddFloat(TEXT("Yaw offset (deg)"), &FSwampDroneConfig::YawOffsetDeg, -360.f, 360.f, 1.f, nullptr);
	AddBool(TEXT("Use MainDrone altitude offset"), &FSwampDroneConfig::bInheritAltitudeOffsetFromMainDrone);
	AddFloat(TEXT("Altitude offset (m)  [height = AltMSL - offset]"), &FSwampDroneConfig::AltitudeOffset, -500.f, 500.f, 0.1f, NotInherit);
	AddFloat(TEXT("Max propeller spin (deg/s)"), &FSwampDroneConfig::MaxPropSpinDegPerSec, 0.f, 20000.f, 50.f, nullptr);

	// --- cot sang ---
	AddBool(TEXT("Light pillar"), &FSwampDroneConfig::bShowLightPillar);
	AddBool(TEXT("Auto light colour (by number)"), &FSwampDroneConfig::bAutoLightColor);
	AddRow(TEXT("Light colour"), SNew(SBox).WidthOverride(56.f).HeightOverride(20.f)
	[
		SNew(SColorBlock)
		.Color_Lambda([this, Index]()
		{
			if (!Manager || !WorkingConfigs.IsValidIndex(Index))
			{
				return FLinearColor::Black;
			}
			const FSwampDroneConfig& C = WorkingConfigs[Index];
			return C.bAutoLightColor ? Manager->GetPaletteColorForId(Index + 1) : C.LightColor;
		})
	]);
	AddRow(TEXT("  manual R"), MakeSpin(
		[Cfg]() { const FSwampDroneConfig* C = Cfg(); return C ? C->LightColor.R : 0.f; },
		[Cfg](float V) { if (FSwampDroneConfig* C = Cfg()) { C->LightColor.R = V; } }, 0.f, 1.f, 0.01f, ManualColor));
	AddRow(TEXT("  manual G"), MakeSpin(
		[Cfg]() { const FSwampDroneConfig* C = Cfg(); return C ? C->LightColor.G : 0.f; },
		[Cfg](float V) { if (FSwampDroneConfig* C = Cfg()) { C->LightColor.G = V; } }, 0.f, 1.f, 0.01f, ManualColor));
	AddRow(TEXT("  manual B"), MakeSpin(
		[Cfg]() { const FSwampDroneConfig* C = Cfg(); return C ? C->LightColor.B : 0.f; },
		[Cfg](float V) { if (FSwampDroneConfig* C = Cfg()) { C->LightColor.B = V; } }, 0.f, 1.f, 0.01f, ManualColor));
	AddFloat(TEXT("Light brightness"), &FSwampDroneConfig::LightBrightness, 0.f, 100.f, 0.1f, nullptr);

	// Cot trai: cac dong cai dat (cuon duoc). Cot phai: anh xem truoc khung + dong co.
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 12.f, 0.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				Rows
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
			[
				MakePreviewPanel(true)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakePreviewPanel(false)
			]
		];
}
