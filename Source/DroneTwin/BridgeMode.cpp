// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Xem chu thich dau BridgeMode.h.
//
// BridgeMode.cpp
//   Phan 1: ham ho tro + cai dat 3 lop widget co so (UBridgeModeItemWidget, UBridgeMenuWidget,
//           UBridgeLogWidget).
//   Phan 2: ABridgeMode - khoi tao, input, vung kich hoat, menu 3D, hoat anh.
//   Phan 3: ABridgeMode - phan tich start_bridge.bat (Editor), chay/dung tien trinh Python,
//           doc pipe, xac minh goi MAVLink hai giai doan, log.
//
// Luu y ve ma hoa: moi chu Viet trong file nay deu duoc viet duoi dang ma thoat \uXXXX de file
// la ASCII thuan, khong phu thuoc vao viec MSVC doc file la UTF-8 hay ANSI.
// ========================================================================================

#include "BridgeMode.h"

#include "DronePawn.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/InputComponent.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Internationalization/Regex.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Math/RotationMatrix.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

// BRIDGEMODE_HAS_DESKTOP_PLATFORM duoc dinh nghia trong DroneTwin.Build.cs.
// Neu chua sua Build.cs thi coi nhu khong co hop thoai chon file (se dung TlogPath).
#ifndef BRIDGEMODE_HAS_DESKTOP_PLATFORM
#define BRIDGEMODE_HAS_DESKTOP_PLATFORM 0
#endif

#if BRIDGEMODE_HAS_DESKTOP_PLATFORM
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogBridgeMode, Log, All);

namespace BridgeModePrivate
{
	/** Khoa de AddOnScreenDebugMessage ghi de len cung 1 dong "Nhan F". Khong trung 101..110 cua ADronePawn. */
	constexpr uint64 PromptMessageKey = 9531;

	/**
	 * Dat bien moi truong cho tien trinh con. FPlatformProcess::CreateProc cua UE4.27 khong co tham so
	 * moi truong rieng, nen ta dat bien trong chinh tien trinh UE roi khoi phuc ngay sau CreateProc.
	 * Tien trinh con ke thua ban sao cua khoi moi truong tai thoi diem CreateProc.
	 */
	struct FScopedEnvVar
	{
		FScopedEnvVar(const TCHAR* InName, const TCHAR* InValue)
			: Name(InName)
			, Previous(FPlatformMisc::GetEnvironmentVariable(InName))
		{
			FPlatformMisc::SetEnvironmentVar(InName, InValue);
		}

		~FScopedEnvVar()
		{
			// Khoi phuc gia tri cu. Neu truoc do chua dat thi chuoi rong: Python coi PYTHONUNBUFFERED /
			// PYTHONIOENCODING / PYTHONUTF8 rong nhu "khong dat" nen khong gay anh huong sau nay.
			FPlatformMisc::SetEnvironmentVar(*Name, *Previous);
		}

		FScopedEnvVar(const FScopedEnvVar&) = delete;
		FScopedEnvVar& operator=(const FScopedEnvVar&) = delete;

	private:
		FString Name;
		FString Previous;
	};

	/** Gop nhieu khoang trang/tab lien tiep thanh 1 dau cach, cat 2 dau. */
	static FString CollapseSpaces(const FString& In)
	{
		FString Out;
		bool bPrevSpace = false;
		for (int32 i = 0; i < In.Len(); ++i)
		{
			const TCHAR C = In[i];
			if (FChar::IsWhitespace(C))
			{
				if (!bPrevSpace)
				{
					Out.AppendChar(TEXT(' '));
				}
				bPrevSpace = true;
			}
			else
			{
				Out.AppendChar(C);
				bPrevSpace = false;
			}
		}
		Out.TrimStartAndEndInline();
		return Out;
	}

	/**
	 * Heuristic: UE4.27 gop stderr vao cung pipe voi stdout (CreateProc chi nhan 1 pipe ghi),
	 * nen khong phan biet duoc stdout/stderr that su. Dong co dau hieu loi duoc to mau [PY-ERR].
	 */
	static bool LooksLikeError(const FString& Line)
	{
		static const TCHAR* Needles[] = {
			TEXT("Traceback"), TEXT("Error"), TEXT("Exception"), TEXT("[X]"),
			TEXT("ModuleNotFound"), TEXT("l\u1ED7i"), TEXT("Kh\u00F4ng t\u00ECm th\u1EA5y"),
			TEXT("th\u1EA5t b\u1EA1i")
		};
		for (const TCHAR* Needle : Needles)
		{
			if (Line.Contains(Needle, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}
}

// =========================================================================================
//  UBridgeModeItemWidget
// =========================================================================================

void UBridgeModeItemWidget::SetItemText(const FText& InText)
{
	if (TitleText)
	{
		TitleText->SetText(InText);
	}
}

void UBridgeModeItemWidget::SetVisualState(bool bInFocused, bool bInDisabled)
{
	if (bStateInitialised && bInFocused == bLastFocused && bInDisabled == bLastDisabled)
	{
		return;
	}
	bStateInitialised = true;
	bLastFocused = bInFocused;
	bLastDisabled = bInDisabled;

	// Mac dinh: muc bi khoa thi lam mo. Blueprint them hieu ung rieng qua OnVisualStateChanged.
	SetRenderOpacity(bInDisabled ? 0.4f : 1.f);
	OnVisualStateChanged(bInFocused, bInDisabled);
}

// =========================================================================================
//  UBridgeMenuWidget
// =========================================================================================

void UBridgeMenuWidget::Bind(ABridgeMode* InOwner)
{
	Owner = InOwner;
	RefreshAll();
}

void UBridgeMenuWidget::RebuildItems()
{
	if (!ModeListBox)
	{
		return;
	}

	ModeListBox->ClearChildren();
	ModeItems.Reset();

	if (!ModeItemClass || !Owner)
	{
		return;
	}

	const int32 Count = Owner->GetModes().Num();
	for (int32 i = 0; i < Count; ++i)
	{
		UBridgeModeItemWidget* Item = CreateWidget<UBridgeModeItemWidget>(this, ModeItemClass);
		if (!Item)
		{
			continue;
		}
		if (UVerticalBoxSlot* BoxSlot = ModeListBox->AddChildToVerticalBox(Item))
		{
			BoxSlot->SetPadding(FMargin(0.f, 4.f));
		}
		ModeItems.Add(Item);
	}
}

void UBridgeMenuWidget::RefreshAll()
{
	if (!Owner)
	{
		return;
	}

	const FText Banner = Owner->GetBannerText();
	if (BannerText)
	{
		BannerText->SetText(Banner);
	}

	const int32 Count = Owner->GetModes().Num();
	if (ModeListBox)
	{
		if (!ModeItemClass)
		{
			if (!bItemClassWarned)
			{
				bItemClassWarned = true;
				UE_LOG(LogBridgeMode, Warning, TEXT("UBridgeMenuWidget: ModeItemClass chua duoc gan trong Widget Blueprint cua menu - danh sach mode se trong."));
			}
		}
		else if (ModeItems.Num() != Count)
		{
			RebuildItems();
		}

		const bool bLocked = Owner->IsModesLocked();
		for (int32 i = 0; i < ModeItems.Num(); ++i)
		{
			if (UBridgeModeItemWidget* Item = ModeItems[i])
			{
				Item->SetItemText(Owner->GetModeItemText(i));
				Item->SetVisualState(Owner->GetFocusIndex() == i, bLocked);
			}
		}
	}

	if (StopBarText)
	{
		StopBarText->SetText(Owner->GetStopBarText());
	}

	// Thanh "Dung mode" luon sang va luon chon duoc, ke ca khi cac mode bi khoa.
	if (StopBar)
	{
		StopBar->SetRenderOpacity(1.f);
	}

	const bool bStopFocused = (Owner->GetFocusIndex() == Count);
	if (!bStopStateInitialised || bStopFocused != bLastStopFocused)
	{
		bStopStateInitialised = true;
		bLastStopFocused = bStopFocused;
		OnStopBarFocusChanged(bStopFocused);
	}

	OnBridgeStateChanged(Owner->GetUIState(), Banner);
}

// =========================================================================================
//  UBridgeLogWidget
// =========================================================================================

void UBridgeLogWidget::Bind(ABridgeMode* InOwner)
{
	Owner = InOwner;
	if (!Owner)
	{
		return;
	}

	// Phat lai cac dong da co (widget co the duoc tao sau khi log da bat dau).
	for (const FBridgeLogLine& Line : Owner->GetLogLines())
	{
		AppendLine(Line);
	}
}

void UBridgeLogWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (ToggleButton)
	{
		ToggleButton->OnClicked.AddUniqueDynamic(this, &UBridgeLogWidget::HandleToggleClicked);
	}

	// Mac dinh an khi bat dau Play.
	SetPanelVisible(bPanelVisible);
}

void UBridgeLogWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// ScrollToEnd chi dung sau khi Slate tinh lai kich thuoc => lam o frame sau khi them dong.
	if (bScrollPending && bPanelVisible && LogScroll)
	{
		LogScroll->ScrollToEnd();
		bScrollPending = false;
	}
}

void UBridgeLogWidget::HandleToggleClicked()
{
	SetPanelVisible(!bPanelVisible);
}

void UBridgeLogWidget::SetPanelVisible(bool bVisible)
{
	bPanelVisible = bVisible;
	if (LogPanel)
	{
		LogPanel->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (bVisible)
	{
		bScrollPending = true;
	}
	OnPanelVisibilityChanged(bVisible);
}

void UBridgeLogWidget::AppendLine(const FBridgeLogLine& Line)
{
	if (!LogScroll || !WidgetTree)
	{
		return;
	}

	const TCHAR* Prefix = TEXT("[UE4] ");
	FLinearColor Color = ColorUE4;
	switch (Line.Source)
	{
	case EBridgeLogSource::Python:      Prefix = TEXT("[PY] ");     Color = ColorPython;      break;
	case EBridgeLogSource::PythonError: Prefix = TEXT("[PY-ERR] "); Color = ColorPythonError; break;
	default: break;
	}

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	if (!Text)
	{
		return;
	}

	// Gan truoc khi AddChild: Slate widget chua duoc tao nen thuoc tinh co hieu luc ngay.
	Text->SetAutoWrapText(true);
	Text->SetText(FText::FromString(FString(Prefix) + Line.Text));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FMath::Max(6, FontSize)));

	LogScroll->AddChild(Text);

	const int32 Limit = FMath::Max(10, MaxLines);
	while (LogScroll->GetChildrenCount() > Limit)
	{
		LogScroll->RemoveChildAt(0);
	}

	bScrollPending = true;
}

// =========================================================================================
//  ABridgeMode - khoi tao
// =========================================================================================

ABridgeMode::ABridgeMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Menu 3D: widget trong khong gian the gioi, khong va cham, 2 mat, nen trong suot.
	MenuWidgetComp = CreateDefaultSubobject<UWidgetComponent>(TEXT("MenuWidgetComp"));
	MenuWidgetComp->SetupAttachment(Root);
	MenuWidgetComp->SetWidgetSpace(EWidgetSpace::World);
	MenuWidgetComp->SetDrawSize(MenuDrawSize);
	MenuWidgetComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MenuWidgetComp->SetTwoSided(true);
	MenuWidgetComp->SetBlendMode(EWidgetBlendMode::Transparent);
	MenuWidgetComp->SetTickWhenOffscreen(true);
	MenuWidgetComp->SetVisibility(false);
}

void ABridgeMode::BeginPlay()
{
	Super::BeginPlay();

	ResolveReferences();

	// Tao widget cua menu 3D (neu da gan lop trong Details).
	if (MenuWidgetClass)
	{
		MenuWidgetComp->SetWidgetClass(MenuWidgetClass);
		MenuWidgetComp->SetDrawSize(MenuDrawSize);
		MenuWidgetComp->InitWidget();
		MenuWidget = Cast<UBridgeMenuWidget>(MenuWidgetComp->GetUserWidgetObject());
		if (MenuWidget)
		{
			MenuWidget->Bind(this);
		}
		else
		{
			AddLog(EBridgeLogSource::UE4, TEXT("MenuWidgetClass kh\u00F4ng k\u1EBF th\u1EEBa UBridgeMenuWidget - menu 3D s\u1EBD kh\u00F4ng ho\u1EA1t \u0111\u1ED9ng."));
		}
	}
	else
	{
		AddLog(EBridgeLogSource::UE4, TEXT("Ch\u01B0a g\u00E1n MenuWidgetClass trong Details c\u1EE7a ABridgeMode (xem brmodebp.txt)."));
	}
	MenuWidgetComp->SetVisibility(false);

	EnsureControllerBound();

	if (Modes.Num() == 0)
	{
		AddLog(EBridgeLogSource::UE4, TEXT("Danh s\u00E1ch mode \u0111ang tr\u1ED1ng. Trong Editor h\u00E3y b\u1EA5m 'Refresh Modes From Bat' tr\u00EAn actor n\u00E0y."));
	}
	AddLog(EBridgeLogSource::UE4, TEXT("Bridge Mode s\u1EB5n s\u00E0ng."));
}

void ABridgeMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Luon giet tien trinh con (kill-tree) de cong UDP 14561 khong bi giu sau khi dung Play.
	KillProcess();

	if (IsValid(DronePawn))
	{
		DronePawn->SetRemoteArmKeyBlocked(false);
	}

	if (BoundController)
	{
		if (MenuInputComponent)
		{
			BoundController->PopInputComponent(MenuInputComponent);
		}
		if (KeyInputComponent)
		{
			BoundController->PopInputComponent(KeyInputComponent);
		}
		BoundController = nullptr;
	}

	if (LogWidget)
	{
		LogWidget->RemoveFromParent();
		LogWidget = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void ABridgeMode::BeginDestroy()
{
	// Luoi an toan cuoi cung (vi du hot-reload): khong goi ham engine nang o day.
	if (ProcHandle.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(ProcHandle))
		{
			FPlatformProcess::TerminateProc(ProcHandle, true);
		}
		FPlatformProcess::CloseProc(ProcHandle);
	}
	if (PipeRead || PipeWrite)
	{
		FPlatformProcess::ClosePipe(PipeRead, PipeWrite);
		PipeRead = nullptr;
		PipeWrite = nullptr;
	}
	Super::BeginDestroy();
}

APlayerController* ABridgeMode::GetLocalPC() const
{
	return UGameplayStatics::GetPlayerController(this, 0);
}

void ABridgeMode::ResolveReferences()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!DronePawn)
	{
		DronePawn = Cast<ADronePawn>(UGameplayStatics::GetActorOfClass(World, ADronePawn::StaticClass()));
		if (!DronePawn)
		{
			AddLog(EBridgeLogSource::UE4, TEXT("Kh\u00F4ng t\u00ECm th\u1EA5y ADronePawn trong level - kh\u00F4ng th\u1EC3 x\u00E1c minh g\u00F3i MAVLink."));
		}
	}

	if (!StartBase)
	{
		// Asset /Game/StartBase sinh ra lop Blueprint ten "StartBase_C".
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Candidate = *It;
			if (Candidate && Candidate != this && Candidate->GetClass()->GetName() == TEXT("StartBase_C"))
			{
				StartBase = Candidate;
				break;
			}
		}
		if (!StartBase)
		{
			AddLog(EBridgeLogSource::UE4, TEXT("Kh\u00F4ng t\u00ECm th\u1EA5y actor StartBase_C - d\u00F9ng v\u1ECB tr\u00ED c\u1EE7a ABridgeMode l\u00E0m t\u00E2m k\u00EDch ho\u1EA1t."));
		}
	}
}

void ABridgeMode::EnsureControllerBound()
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
	SetupInputComponents(PC);
	CreateLogWidget(PC);
}

void ABridgeMode::SetupInputComponents(APlayerController* PC)
{
	// --- Phim F (luon lang nghe, nhung chi hanh dong khi pilot dung trong vung kich hoat) ---
	if (!KeyInputComponent)
	{
		KeyInputComponent = NewObject<UInputComponent>(this, UInputComponent::StaticClass(), TEXT("BridgeKeyInput"));
		KeyInputComponent->Priority = 100;
		KeyInputComponent->bBlockInput = false;

		// F khong bi "an": phim F tron khong dung o cho khac khi dang la pilot, con Ctrl+F la action
		// "FIn\u0111rone" cua Level Blueprint phai duoc giu nguyen.
		FInputKeyBinding& FBinding = KeyInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ABridgeMode::HandleKeyF);
		FBinding.bConsumeInput = false;
	}
	PC->PushInputComponent(KeyInputComponent);

	// --- Phim menu: + / - / Enter, uu tien cao nhat, an phim. Chi duoc push khi menu mo. ---
	if (!MenuInputComponent)
	{
		MenuInputComponent = NewObject<UInputComponent>(this, UInputComponent::StaticClass(), TEXT("BridgeMenuInput"));
		MenuInputComponent->Priority = 1000;   // lon hon cac component khac => xu ly truoc
		MenuInputComponent->bBlockInput = false;

		FInputKeyBinding& PlusMain = MenuInputComponent->BindKey(EKeys::Equals, IE_Pressed, this, &ABridgeMode::HandleMenuPlus);
		PlusMain.bConsumeInput = true;
		FInputKeyBinding& PlusPad = MenuInputComponent->BindKey(EKeys::Add, IE_Pressed, this, &ABridgeMode::HandleMenuPlus);
		PlusPad.bConsumeInput = true;
		FInputKeyBinding& MinusMain = MenuInputComponent->BindKey(EKeys::Hyphen, IE_Pressed, this, &ABridgeMode::HandleMenuMinus);
		MinusMain.bConsumeInput = true;
		FInputKeyBinding& MinusPad = MenuInputComponent->BindKey(EKeys::Subtract, IE_Pressed, this, &ABridgeMode::HandleMenuMinus);
		MinusPad.bConsumeInput = true;
		FInputKeyBinding& EnterKey = MenuInputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ABridgeMode::HandleMenuEnter);
		EnterKey.bConsumeInput = true;
	}
}

void ABridgeMode::CreateLogWidget(APlayerController* PC)
{
	if (LogWidget || !LogWidgetClass)
	{
		if (!LogWidgetClass)
		{
			UE_LOG(LogBridgeMode, Warning, TEXT("LogWidgetClass chua duoc gan - bang log 2D se khong hien (log van ghi vao Output Log)."));
		}
		return;
	}

	LogWidget = CreateWidget<UBridgeLogWidget>(PC, LogWidgetClass);
	if (LogWidget)
	{
		LogWidget->Bind(this);
		// Z=3: nam DUOI cac HUD co Z > 3 (vi du wd_help neu duoc doi len Z > 3).
		LogWidget->AddToViewport(LogZOrder);
	}
}

// =========================================================================================
//  Pilot, vung kich hoat
// =========================================================================================

bool ABridgeMode::IsPilotPawn(const APawn* Pawn) const
{
	if (!Pawn || Pawn->IsA(ADronePawn::StaticClass()))
	{
		return false;
	}
	if (PilotClassOverride)
	{
		return Pawn->IsA(PilotClassOverride);
	}
	// BP_pilot ke thua ACharacter (da kiem tra trong asset).
	return Pawn->IsA(ACharacter::StaticClass());
}

void ABridgeMode::GetAnchor(FVector& OutOrigin, float& OutRadius) const
{
	if (StartBase)
	{
		FVector Extent = FVector::ZeroVector;
		StartBase->GetActorBounds(false, OutOrigin, Extent);
		OutRadius = FMath::Max(Extent.X, Extent.Y) + TriggerPadding;
	}
	else
	{
		OutOrigin = GetActorLocation();
		OutRadius = TriggerPadding;
	}
}

void ABridgeMode::UpdatePilotAndZone()
{
	APlayerController* PC = GetLocalPC();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;

	bPilotPossessed = IsPilotPawn(Pawn);
	bPilotInZone = false;

	if (bPilotPossessed)
	{
		FVector Origin = FVector::ZeroVector;
		float Radius = 0.f;
		GetAnchor(Origin, Radius);
		bPilotInZone = FVector::Dist2D(Pawn->GetActorLocation(), Origin) <= Radius;
	}
}

void ABridgeMode::DrawPrompt() const
{
	if (bShowPrompt && GEngine && bPilotPossessed && bPilotInZone && !bMenuOpen)
	{
		GEngine->AddOnScreenDebugMessage(BridgeModePrivate::PromptMessageKey, 0.f, FColor::Cyan,
			TEXT("Nh\u1EA5n F \u0111\u1EC3 m\u1EDF menu Bridge Mode"));
	}
}

// =========================================================================================
//  Phim: handler chi xep hang, ProcessPendingKey xu ly o Tick
// =========================================================================================

void ABridgeMode::HandleKeyF()
{
	APlayerController* PC = GetLocalPC();
	if (PC && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl)))
	{
		return; // Ctrl+F thuoc ve action "FIn\u0111rone" (bat/tat cot sang cua drone).
	}
	PendingKeys.Add(EPendingKey::Toggle);
}

void ABridgeMode::HandleMenuPlus()
{
	if (bMenuOpen)
	{
		PendingKeys.Add(EPendingKey::Plus);
	}
}

void ABridgeMode::HandleMenuMinus()
{
	if (bMenuOpen)
	{
		PendingKeys.Add(EPendingKey::Minus);
	}
}

void ABridgeMode::HandleMenuEnter()
{
	// Khi dang lai drone (possess ADronePawn) Enter KHONG duoc tuong tac voi menu.
	APlayerController* PC = GetLocalPC();
	if (bMenuOpen && PC && IsPilotPawn(PC->GetPawn()))
	{
		PendingKeys.Add(EPendingKey::Confirm);
	}
}

void ABridgeMode::ProcessPendingKey()
{
	if (PendingKeys.Num() == 0)
	{
		return;
	}
	TArray<EPendingKey> Local = MoveTemp(PendingKeys);
	PendingKeys.Reset();

	for (const EPendingKey Key : Local)
	{
		switch (Key)
		{
		case EPendingKey::Toggle:
			if (bMenuOpen)
			{
				CloseMenu();
			}
			else if (bPilotPossessed && bPilotInZone)
			{
				OpenMenu();
			}
			break;

		case EPendingKey::Plus:
			if (bMenuOpen && bPilotPossessed)
			{
				MoveFocus(bPlusMovesUp ? -1 : +1);
			}
			break;

		case EPendingKey::Minus:
			if (bMenuOpen && bPilotPossessed)
			{
				MoveFocus(bPlusMovesUp ? +1 : -1);
			}
			break;

		case EPendingKey::Confirm:
			if (!bMenuOpen || !bPilotPossessed)
			{
				break;
			}
			if (FocusIndex >= Modes.Num())
			{
				// Thanh duoi cung: dung mode dang chay, hoac dong menu neu khong co mode nao chay.
				if (IsModesLocked())
				{
					StopMode();
				}
				else
				{
					CloseMenu();
				}
			}
			else if (!IsModesLocked())
			{
				RequestStartMode(FocusIndex);
			}
			break;

		default:
			break;
		}
	}
}

void ABridgeMode::ClampFocus()
{
	FocusIndex = FMath::Clamp(FocusIndex, 0, Modes.Num());
	if (IsModesLocked())
	{
		FocusIndex = Modes.Num(); // chi con thanh "Dung mode" chon duoc
	}
}

void ABridgeMode::MoveFocus(int32 Direction)
{
	const int32 Count = Modes.Num() + 1; // N mode + thanh "Dung mode"
	if (IsModesLocked())
	{
		FocusIndex = Modes.Num();
	}
	else
	{
		FocusIndex = (FocusIndex + Direction + Count) % Count;
	}
	NotifyUI();
}

// =========================================================================================
//  Menu 3D: mo / dong / dat vi tri / hoat anh
// =========================================================================================

void ABridgeMode::ComputeMenuPlacement()
{
	FVector Origin = FVector::ZeroVector;
	float RadiusWithPadding = 0.f;
	GetAnchor(Origin, RadiusWithPadding);
	const float BoundsRadius = StartBase ? FMath::Max(0.f, RadiusWithPadding - TriggerPadding) : 0.f;

	APlayerController* PC = GetLocalPC();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;

	// Vector ngang tu pilot toi StartBase. "Ben phai" = phai theo huong nhin cua pilot ve phia StartBase.
	FVector ToBase = FVector::ForwardVector;
	if (Pawn)
	{
		FVector D = Origin - Pawn->GetActorLocation();
		D.Z = 0.f;
		if (!D.IsNearlyZero())
		{
			ToBase = D.GetSafeNormal();
		}
		else
		{
			ToBase = Pawn->GetActorForwardVector().GetSafeNormal2D();
		}
	}

	// UE: Right = Up x Forward.
	MenuRightVector = FVector::CrossProduct(FVector::UpVector, ToBase).GetSafeNormal();
	MenuFinalLocation = Origin + MenuRightVector * (BoundsRadius + MenuRightOffset) + FVector(0.f, 0.f, MenuHeightOffset);

	if (Pawn)
	{
		FVector ToPilot = Pawn->GetActorLocation() - MenuFinalLocation;
		ToPilot.Z = 0.f;
		if (!ToPilot.IsNearlyZero())
		{
			MenuLastRotation = FRotationMatrix::MakeFromX(ToPilot).Rotator();
		}
	}
}

void ABridgeMode::OpenMenu()
{
	if (bMenuOpen)
	{
		return;
	}
	if (!MenuWidget)
	{
		AddLog(EBridgeLogSource::UE4, TEXT("Kh\u00F4ng th\u1EC3 m\u1EDF menu: ch\u01B0a c\u00F3 MenuWidget (xem MenuWidgetClass)."));
		return;
	}
	APlayerController* PC = GetLocalPC();
	if (!PC || !MenuInputComponent)
	{
		return;
	}

	if (!DronePawn)
	{
		ResolveReferences();
	}

	ComputeMenuPlacement();

	bMenuOpen = true;
	MenuAnim = EMenuAnim::SlidingIn;
	MenuWidgetComp->SetVisibility(true);

	// Bat input uu tien cao + chan phim ARM cua drone trong luc menu mo (xem ADronePawn::SetRemoteArmKeyBlocked).
	PC->PushInputComponent(MenuInputComponent);
	if (IsValid(DronePawn))
	{
		DronePawn->SetRemoteArmKeyBlocked(true);
	}
	bArmUnblockPending = false;

	FocusIndex = IsModesLocked() ? Modes.Num() : 0;
	NotifyUI();
}

void ABridgeMode::CloseMenu()
{
	if (!bMenuOpen)
	{
		return;
	}
	bMenuOpen = false;
	MenuAnim = EMenuAnim::SlidingOut;

	// Nha input menu ngay.
	if (BoundController && MenuInputComponent)
	{
		BoundController->PopInputComponent(MenuInputComponent);
	}
	PendingKeys.Reset();

	// Chua mo khoa phim ARM ngay: nguoi dung vua bam Enter de dong menu, neu mo khoa luc phim con giu
	// thi ADronePawn se thay "Enter vua nhan" va ARM drone. UpdateArmUnblock cho den khi Enter duoc nha.
	bArmUnblockPending = true;
}

void ABridgeMode::ToggleMenu()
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

void ABridgeMode::UpdateArmUnblock()
{
	if (!bArmUnblockPending)
	{
		return;
	}
	if (bMenuOpen)
	{
		bArmUnblockPending = false; // menu mo lai: van dang chan
		return;
	}
	APlayerController* PC = GetLocalPC();
	const bool bEnterHeld = PC && (PC->IsInputKeyDown(EKeys::Enter) || PC->IsInputKeyDown(EKeys::Gamepad_Special_Right));
	if (!bEnterHeld)
	{
		if (IsValid(DronePawn))
		{
			DronePawn->SetRemoteArmKeyBlocked(false);
		}
		bArmUnblockPending = false;
	}
}

void ABridgeMode::UpdateMenuAnimation(float DeltaSeconds)
{
	if (MenuAnim == EMenuAnim::Hidden || !MenuWidgetComp)
	{
		return;
	}

	const float Duration = FMath::Max(0.05f, MenuAnimDuration);
	if (MenuAnim == EMenuAnim::SlidingIn)
	{
		AnimAlpha += DeltaSeconds / Duration;
		if (AnimAlpha >= 1.f)
		{
			AnimAlpha = 1.f;
			MenuAnim = EMenuAnim::Shown;
		}
	}
	else if (MenuAnim == EMenuAnim::SlidingOut)
	{
		AnimAlpha -= DeltaSeconds / Duration;
		if (AnimAlpha <= 0.f)
		{
			AnimAlpha = 0.f;
			MenuAnim = EMenuAnim::Hidden;
			MenuWidgetComp->SetVisibility(false);
			return;
		}
	}

	// Fade-In Right: tu ben phai (cach MenuSlideDistance) truot ve vi tri cuoi va hien dan.
	// Fade-Out Right: nguoc lai. Easing out-cubic.
	const float Eased = 1.f - FMath::Pow(1.f - AnimAlpha, 3.f);
	const FVector Location = MenuFinalLocation + MenuRightVector * MenuSlideDistance * (1.f - Eased);

	// Mat truoc cua menu huong ve pilot (chi xoay quanh truc dung).
	APlayerController* PC = GetLocalPC();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn)
	{
		FVector ToPilot = Pawn->GetActorLocation() - Location;
		ToPilot.Z = 0.f;
		if (!ToPilot.IsNearlyZero())
		{
			MenuLastRotation = FRotationMatrix::MakeFromX(ToPilot).Rotator();
		}
	}

	MenuWidgetComp->SetWorldLocationAndRotation(Location, MenuLastRotation);
	MenuWidgetComp->SetWorldScale3D(FVector(MenuScale));
	MenuWidgetComp->SetTintColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, Eased));
}

// =========================================================================================
//  Tick
// =========================================================================================

void ABridgeMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	EnsureControllerBound();
	UpdatePilotAndZone();

	// Dang lai drone (Tab) hoac pilot di ra xa => dong menu. Tien trinh Python KHONG bi dung.
	if (bMenuOpen && (!bPilotPossessed || (bAutoCloseOnLeave && !bPilotInZone)))
	{
		CloseMenu();
	}

	ProcessPendingKey();
	ProcessPendingStart();
	UpdateArmUnblock();
	DrawPrompt();

	PumpProcessOutput(false);
	UpdateVerification();
	UpdateMenuAnimation(DeltaSeconds);
}

// =========================================================================================
//  Hien thi chu cho UI
// =========================================================================================

FText ABridgeMode::GetBannerText() const
{
	const int32 Number = Modes.IsValidIndex(RunningModeArrayIndex) ? Modes[RunningModeArrayIndex].ModeIndex : 0;
	switch (UIState)
	{
	case EBridgeUIState::Loading:
		return FText::FromString(FString::Printf(TEXT("\u0110ang kh\u1EDFi \u0111\u1ED9ng Mode %d... ch\u1EDD g\u00F3i d\u1EEF li\u1EC7u \u0111\u1EA7u ti\u00EAn"), Number));
	case EBridgeUIState::Active:
		return FText::FromString(FString::Printf(TEXT("Mode %d \u0111ang ho\u1EA1t \u0111\u1ED9ng"), Number));
	case EBridgeUIState::Error:
		return FText::FromString(TEXT("L\u1ED7i khi th\u1EF1c hi\u1EC7n mode, vui l\u00F2ng xem th\u00F4ng tin trong log"));
	case EBridgeUIState::Idle:
	default:
		return LastIdleMessage.IsEmpty()
			? FText::FromString(TEXT("Ch\u1ECDn 1 Mode \u0111\u1EC3 kh\u1EDFi \u0111\u1ED9ng ([+/-] + Enter)"))
			: FText::FromString(LastIdleMessage);
	}
}

FText ABridgeMode::GetModeItemText(int32 ModeArrayIndex) const
{
	if (!Modes.IsValidIndex(ModeArrayIndex))
	{
		return FText::GetEmpty();
	}
	const FBridgeModeEntry& Entry = Modes[ModeArrayIndex];
	return FText::FromString(FString::Printf(TEXT("Kh\u1EDFi \u0111\u1ED9ng Mode %d: \"%s\""), Entry.ModeIndex, *Entry.Title));
}

FText ABridgeMode::GetStopBarText() const
{
	return FText::FromString(TEXT("D\u1EEBng Mode / \u0110\u00F3ng danh s\u00E1ch"));
}

void ABridgeMode::NotifyUI()
{
	ClampFocus();
	if (MenuWidget)
	{
		MenuWidget->RefreshAll();
	}
	OnStateChanged.Broadcast();
}

void ABridgeMode::SetUIState(EBridgeUIState NewState)
{
	UIState = NewState;
	NotifyUI();
}

// =========================================================================================
//  Chay / dung tien trinh Python
// =========================================================================================

void ABridgeMode::RequestStartMode(int32 ModeArrayIndex)
{
	if (!Modes.IsValidIndex(ModeArrayIndex))
	{
		AddLog(EBridgeLogSource::UE4, TEXT("Ch\u1EC9 s\u1ED1 mode kh\u00F4ng h\u1EE3p l\u1EC7."));
		return;
	}
	if (IsModesLocked())
	{
		return; // dang Loading/Active: cac Mode 1..N bi khoa
	}
	// Viec chay that su (co the mo hop thoai chon file, la thao tac chan) de sang Tick ke tiep
	// de khong chay ben trong luc UE dang xu ly input.
	PendingStartIndex = ModeArrayIndex;
}

void ABridgeMode::ProcessPendingStart()
{
	if (PendingStartIndex == INDEX_NONE)
	{
		return;
	}
	const int32 Index = PendingStartIndex;
	PendingStartIndex = INDEX_NONE;

	if (!Modes.IsValidIndex(Index) || IsModesLocked())
	{
		return;
	}
	const FBridgeModeEntry& Entry = Modes[Index];

	FString TlogFile;
	if (Entry.bNeedsTlogPath)
	{
		FString Picked;
		const EPickResult Result = PickTlogFile(Picked);

		if (Result == EPickResult::Cancelled)
		{
			// Nguoi dung huy hop thoai: ve Idle, KHONG bao loi.
			LastIdleMessage = TEXT("\u0110\u00E3 h\u1EE7y ch\u1ECDn t\u1EC7p log");
			AddLog(EBridgeLogSource::UE4, TEXT("Ng\u01B0\u1EDDi d\u00F9ng \u0111\u00E3 h\u1EE7y ch\u1ECDn t\u1EC7p .tlog - quay l\u1EA1i tr\u1EA1ng th\u00E1i ch\u1EDD."));
			SetUIState(EBridgeUIState::Idle);
			return;
		}

		if (Result == EPickResult::Selected)
		{
			TlogFile = Picked;
		}
		else
		{
			// Khong co DesktopPlatform: dung duong dan khai bao san trong Details.
			AddLog(EBridgeLogSource::UE4, TEXT("Kh\u00F4ng m\u1EDF \u0111\u01B0\u1EE3c h\u1ED9p tho\u1EA1i ch\u1ECDn t\u1EC7p - d\u00F9ng TlogPath trong Details."));
			if (!ResolveTlogFromProperty(TlogFile))
			{
				RunningModeArrayIndex = Index;
				EnterError(FString::Printf(TEXT("TlogPath r\u1ED7ng ho\u1EB7c t\u1EC7p kh\u00F4ng t\u1ED3n t\u1EA1i: '%s'"), *TlogPath.FilePath));
				return;
			}
		}

		if (!IFileManager::Get().FileExists(*TlogFile))
		{
			RunningModeArrayIndex = Index;
			EnterError(FString::Printf(TEXT("T\u1EC7p .tlog kh\u00F4ng t\u1ED3n t\u1EA1i: '%s'"), *TlogFile));
			return;
		}
	}

	LaunchMode(Index, TlogFile);
}

bool ABridgeMode::ResolveTlogFromProperty(FString& OutPath)
{
	FString Path = TlogPath.FilePath;
	if (Path.IsEmpty())
	{
		return false;
	}
	if (FPaths::IsRelative(Path))
	{
		Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Path);
	}
	OutPath = Path;
	return IFileManager::Get().FileExists(*Path);
}

ABridgeMode::EPickResult ABridgeMode::PickTlogFile(FString& OutPath)
{
#if BRIDGEMODE_HAS_DESKTOP_PLATFORM
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform)
	{
		return EPickResult::Unavailable;
	}

	// Cua so cha cho hop thoai: cua so game dang hoat dong.
	const void* ParentWindow = nullptr;
	if (FSlateApplication::IsInitialized())
	{
		ParentWindow = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
	}

	// Thu muc mac dinh: thu muc lan truoc, hoac Documents/Mission Planner/logs, hoac Documents.
	FString DefaultDir = LastTlogDir;
	if (DefaultDir.IsEmpty() || !IFileManager::Get().DirectoryExists(*DefaultDir))
	{
		const FString MissionPlannerLogs = FPaths::Combine(FString(FPlatformProcess::UserDir()), TEXT("Mission Planner/logs"));
		DefaultDir = IFileManager::Get().DirectoryExists(*MissionPlannerLogs) ? MissionPlannerLogs : FString(FPlatformProcess::UserDir());
	}
	FPaths::MakePlatformFilename(DefaultDir);

	// Con tro chuot: hop thoai cua he dieu hanh la cua so rieng, nhung de nguoi dung thay con tro khi
	// quay lai game thi luu va khoi phuc trang thai hien thi con tro.
	APlayerController* PC = GetLocalPC();
	const bool bPrevCursor = PC ? PC->bShowMouseCursor : false;
	if (PC)
	{
		PC->bShowMouseCursor = true;
	}

	AddLog(EBridgeLogSource::UE4, TEXT("M\u1EDF h\u1ED9p tho\u1EA1i ch\u1ECDn t\u1EC7p .tlog..."));

	// LUU Y: OpenFileDialog la thao tac chan (modal) tren game thread - game dung hinh trong luc mo.
	// API chi tra ve bool nen khong phan biet duoc "nguoi dung huy" va "loi mo hop thoai": ca hai deu
	// duoc coi la huy. Truong hop khong co module/platform da tra ve Unavailable o tren.
	TArray<FString> Files;
	const bool bOk = DesktopPlatform->OpenFileDialog(
		ParentWindow,
		TEXT("Ch\u1ECDn t\u1EC7p nh\u1EADt k\u00FD bay MAVLink (.tlog)"),
		DefaultDir,
		FString(),
		TEXT("MAVLink log (*.tlog)|*.tlog|T\u1EA5t c\u1EA3 t\u1EC7p (*.*)|*.*"),
		EFileDialogFlags::None,
		Files);

	// Tra focus + trang thai phim cho game: phim Enter dung de bam OK co the bi ket "dang nhan".
	if (PC)
	{
		PC->bShowMouseCursor = bPrevCursor;
		PC->FlushPressedKeys();
	}
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}

	if (bOk && Files.Num() > 0)
	{
		OutPath = FPaths::ConvertRelativePathToFull(Files[0]);
		LastTlogDir = FPaths::GetPath(OutPath);
		AddLog(EBridgeLogSource::UE4, FString::Printf(TEXT("\u0110\u00E3 ch\u1ECDn t\u1EC7p: %s"), *OutPath));
		return EPickResult::Selected;
	}
	return EPickResult::Cancelled;
#else
	return EPickResult::Unavailable;
#endif
}

void ABridgeMode::LaunchMode(int32 ModeArrayIndex, const FString& TlogFile)
{
	if (!Modes.IsValidIndex(ModeArrayIndex))
	{
		return;
	}

	if (!IsValid(DronePawn))
	{
		DronePawn = nullptr;
		ResolveReferences();
	}
	if (!DronePawn)
	{
		RunningModeArrayIndex = ModeArrayIndex;
		EnterError(TEXT("Kh\u00F4ng c\u00F3 ADronePawn trong level n\u00EAn kh\u00F4ng th\u1EC3 x\u00E1c minh g\u00F3i MAVLink."));
		return;
	}

	KillProcess(); // dam bao khong con tien trinh cu

	const FBridgeModeEntry& Entry = Modes[ModeArrayIndex];

	// Thu muc lam viec = thu muc chua start_bridge.bat (script Python dung duong dan tuong doi).
	const FString BatFull = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), BatRelativePath);
	FString WorkDir = FPaths::GetPath(BatFull);
	if (!IFileManager::Get().DirectoryExists(*WorkDir))
	{
		WorkDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), TEXT("Bridge"));
	}
	FPaths::MakePlatformFilename(WorkDir);

	FString Args = Entry.Arguments;
	if (Entry.bNeedsTlogPath)
	{
		FString PlatformTlog = TlogFile;
		FPaths::MakePlatformFilename(PlatformTlog);
		Args.ReplaceInline(TEXT("%user_path%"), *PlatformTlog, ESearchCase::IgnoreCase);
	}
	const FString Exe = PythonExecutableOverride.IsEmpty() ? Entry.Executable : PythonExecutableOverride;

	// Dat lai trang thai lien ket: tranh Seq cua bridge moi (bat dau tu 0) bi bo loc Seq cua ADronePawn
	// loai nham, va lay moc dem goi de xac minh giai doan 1.
	DronePawn->ResetLinkState();
	BaselinePacketCount = DronePawn->GetValidPacketCount();

	PipeBuffer.Reset();
	bStalledPromptSeen = false;
	FPlatformProcess::CreatePipe(PipeRead, PipeWrite);

	{
		// PYTHONUNBUFFERED=1 : khi stdout la pipe, Python mac dinh dem theo khoi (vai KB) => log chi hien
		//                      rat tre hoac khi thoat. Dat =1 de moi dong print() ra ngay lap tuc.
		// PYTHONIOENCODING=utf-8 va PYTHONUTF8=1 : pipe khong co console nen Python dung code page he thong
		//                      (vi du cp1252) va in tieng Viet bi loi/UnicodeEncodeError. file .bat tranh
		//                      viec nay bang "chcp 65001"; o day ta ep Python dung UTF-8 truc tiep.
		BridgeModePrivate::FScopedEnvVar EnvUnbuffered(TEXT("PYTHONUNBUFFERED"), TEXT("1"));
		BridgeModePrivate::FScopedEnvVar EnvIoEncoding(TEXT("PYTHONIOENCODING"), TEXT("utf-8"));
		BridgeModePrivate::FScopedEnvVar EnvUtf8(TEXT("PYTHONUTF8"), TEXT("1"));

		// bLaunchDetached=false: tien trinh con thuoc UE (bi giet theo). Hidden: khong hien cua so console.
		// PipeWrite: dau ghi cua pipe gan vao stdout (UE4.27 cung gan stderr vao day).
		ProcHandle = FPlatformProcess::CreateProc(*Exe, *Args, false, true, true, &ProcessId, 0, *WorkDir, PipeWrite);
	}

	RunningModeArrayIndex = ModeArrayIndex;

	if (!ProcHandle.IsValid())
	{
		FPlatformProcess::ClosePipe(PipeRead, PipeWrite);
		PipeRead = nullptr;
		PipeWrite = nullptr;
		EnterError(FString::Printf(TEXT("Kh\u00F4ng ch\u1EA1y \u0111\u01B0\u1EE3c l\u1EC7nh '%s'. Python \u0111\u00E3 c\u00F3 trong PATH ch\u01B0a (ho\u1EB7c \u0111\u1EB7t PythonExecutableOverride)?"), *Exe));
		return;
	}

	ModeStartTime = FPlatformTime::Seconds();
	LastIdleMessage.Reset();
	FocusIndex = Modes.Num();

	AddLog(EBridgeLogSource::UE4, FString::Printf(TEXT("Ch\u1EA1y Mode %d: %s %s"), Entry.ModeIndex, *Exe, *Args));
	AddLog(EBridgeLogSource::UE4, FString::Printf(TEXT("Th\u01B0 m\u1EE5c l\u00E0m vi\u1EC7c: %s (PID %u)"), *WorkDir, ProcessId));
	SetUIState(EBridgeUIState::Loading);
}

void ABridgeMode::KillProcess()
{
	// Lay not output cuoi truoc khi dong pipe de log khong mat dong cuoi.
	PumpProcessOutput(true);

	if (ProcHandle.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(ProcHandle))
		{
			// kill-tree: giet ca tien trinh con cua Python (neu co). Bridge khong chay duoc khoi finally
			// (nha RC override); SITL tu nha override sau RC_OVERRIDE_TIME, UE tu bao mat link sau 2 s.
			FPlatformProcess::TerminateProc(ProcHandle, true);
		}
		FPlatformProcess::CloseProc(ProcHandle);
	}
	if (PipeRead || PipeWrite)
	{
		FPlatformProcess::ClosePipe(PipeRead, PipeWrite);
		PipeRead = nullptr;
		PipeWrite = nullptr;
	}
	PipeBuffer.Reset();
	ProcessId = 0;
}

void ABridgeMode::StopMode()
{
	if (!IsModesLocked() && !ProcHandle.IsValid())
	{
		return;
	}
	const int32 Number = Modes.IsValidIndex(RunningModeArrayIndex) ? Modes[RunningModeArrayIndex].ModeIndex : 0;
	KillProcess();
	RunningModeArrayIndex = INDEX_NONE;
	LastIdleMessage = FString::Printf(TEXT("\u0110\u00E3 d\u1EEBng Mode %d"), Number);
	AddLog(EBridgeLogSource::UE4, LastIdleMessage);
	FocusIndex = Modes.Num();
	SetUIState(EBridgeUIState::Idle);
}

void ABridgeMode::EnterError(const FString& Reason)
{
	KillProcess();
	AddLog(EBridgeLogSource::UE4, FString::Printf(TEXT("L\u1ED6I: %s"), *Reason));
	LastIdleMessage.Reset();
	// Mo khoa Mode 1..N, dua focus ve mode vua loi de co the thu lai.
	FocusIndex = Modes.IsValidIndex(RunningModeArrayIndex) ? RunningModeArrayIndex : 0;
	SetUIState(EBridgeUIState::Error);
}

void ABridgeMode::FinishNormally()
{
	const int32 Number = Modes.IsValidIndex(RunningModeArrayIndex) ? Modes[RunningModeArrayIndex].ModeIndex : 0;
	KillProcess(); // tien trinh da thoat: chi dong handle va pipe
	RunningModeArrayIndex = INDEX_NONE;
	LastIdleMessage = FString::Printf(TEXT("Mode %d \u0111\u00E3 k\u1EBFt th\u00FAc"), Number);
	AddLog(EBridgeLogSource::UE4, LastIdleMessage);
	FocusIndex = Modes.Num();
	SetUIState(EBridgeUIState::Idle);
}

// =========================================================================================
//  Doc output cua Python
// =========================================================================================

void ABridgeMode::PumpProcessOutput(bool bFlushPartialLine)
{
	if (!PipeRead)
	{
		return;
	}

	// Doc het du lieu dang co (gioi han so lan de khong chiem qua nhieu thoi gian trong 1 frame).
	TArray<uint8> Chunk;
	for (int32 Guard = 0; Guard < 16; ++Guard)
	{
		Chunk.Reset();
		if (!FPlatformProcess::ReadPipeToArray(PipeRead, Chunk) || Chunk.Num() == 0)
		{
			break;
		}
		PipeBuffer.Append(Chunk);
	}

	// Tach dong theo \n hoac \r (Python tren Windows co the in \r\n). Giai ma UTF-8 theo tung dong
	// hoan chinh de tranh cat doi ky tu da byte nam giua hai lan doc.
	auto EmitLine = [this](const uint8* Data, int32 Length)
	{
		FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Data), Length);
		ProcessOutputLine(FString(Converted.Length(), Converted.Get()));
	};

	int32 Start = 0;
	for (int32 i = 0; i < PipeBuffer.Num(); ++i)
	{
		const uint8 Byte = PipeBuffer[i];
		if (Byte == '\n' || Byte == '\r')
		{
			if (i > Start)
			{
				EmitLine(&PipeBuffer[Start], i - Start);
			}
			Start = i + 1;
		}
	}

	if (bFlushPartialLine && Start < PipeBuffer.Num())
	{
		EmitLine(&PipeBuffer[Start], PipeBuffer.Num() - Start);
		Start = PipeBuffer.Num();
	}
	else if (Start == 0 && PipeBuffer.Num() > 8192)
	{
		// Mot "dong" qua dai khong co ky tu xuong dong: day ra de bo dem khong phinh mai.
		EmitLine(&PipeBuffer[0], PipeBuffer.Num());
		Start = PipeBuffer.Num();
	}

	if (Start > 0)
	{
		PipeBuffer.RemoveAt(0, Start, false);
	}
}

void ABridgeMode::ProcessOutputLine(const FString& Line)
{
	FString Trimmed = Line;
	Trimmed.TrimEndInline();
	if (Trimmed.IsEmpty())
	{
		return;
	}

	// Dong nhac cua cmd/batch ("Press any key to continue", "Terminate batch job") nghia la tien trinh
	// dang cho nhap lieu ma khong ai tra loi. Chi danh dau, UpdateVerification se xu ly.
	if (Trimmed.Contains(TEXT("press any key"), ESearchCase::IgnoreCase)
		|| Trimmed.Contains(TEXT("terminate batch job"), ESearchCase::IgnoreCase)
		|| Trimmed.Contains(TEXT("nh\u1EA5n ph\u00EDm b\u1EA5t k\u1EF3"), ESearchCase::IgnoreCase))
	{
		bStalledPromptSeen = true;
	}

	AddLog(BridgeModePrivate::LooksLikeError(Trimmed) ? EBridgeLogSource::PythonError : EBridgeLogSource::Python, Trimmed);
}

// =========================================================================================
//  Xac minh hai giai doan
// =========================================================================================

void ABridgeMode::UpdateVerification()
{
	if (!IsModesLocked())
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	const bool bRunning = ProcHandle.IsValid() && FPlatformProcess::IsProcRunning(ProcHandle);

	int32 ReturnCode = 0;
	if (!bRunning)
	{
		PumpProcessOutput(true); // lay not output con lai de log day du
		if (ProcHandle.IsValid())
		{
			FPlatformProcess::GetProcReturnCode(ProcHandle, &ReturnCode);
		}
	}

	if (bRunning && bStalledPromptSeen)
	{
		EnterError(TEXT("Ti\u1EBFn tr\u00ECnh d\u1EEBng \u1EDF d\u00F2ng nh\u1EAFc ch\u1EDD nh\u1EADp li\u1EC7u (Press any key...)."));
		return;
	}

	const uint32 Count = IsValid(DronePawn) ? DronePawn->GetValidPacketCount() : 0u;

	if (UIState == EBridgeUIState::Loading)
	{
		// Giai doan 1: cho goi MAVLink hop le dau tien toi ADronePawn.
		if (Count > BaselinePacketCount)
		{
			AddLog(EBridgeLogSource::UE4, FString::Printf(TEXT("\u0110\u00E3 nh\u1EADn g\u00F3i d\u1EEF li\u1EC7u \u0111\u1EA7u ti\u00EAn sau %.1f s."), Now - ModeStartTime));
			SetUIState(EBridgeUIState::Active);
			return;
		}
		if (!bRunning)
		{
			EnterError(FString::Printf(TEXT("Ti\u1EBFn tr\u00ECnh Python tho\u00E1t (m\u00E3 %d) tr\u01B0\u1EDBc khi nh\u1EADn \u0111\u01B0\u1EE3c g\u00F3i d\u1EEF li\u1EC7u \u0111\u1EA7u ti\u00EAn."), ReturnCode));
			return;
		}
		if (Now - ModeStartTime > InitTimeoutSeconds)
		{
			EnterError(FString::Printf(TEXT("Qu\u00E1 %.1f s m\u00E0 ch\u01B0a nh\u1EADn \u0111\u01B0\u1EE3c g\u00F3i MAVLink h\u1EE3p l\u1EC7 n\u00E0o."), InitTimeoutSeconds));
		}
		return;
	}

	// Giai doan 2 (Active): tien trinh con song va goi van den deu.
	if (!bRunning)
	{
		if (ReturnCode == 0)
		{
			FinishNormally();
		}
		else
		{
			EnterError(FString::Printf(TEXT("Ti\u1EBFn tr\u00ECnh Python tho\u00E1t b\u1EA5t th\u01B0\u1EDDng (m\u00E3 %d)."), ReturnCode));
		}
		return;
	}

	if (IsValid(DronePawn) && DronePawn->GetSecondsSinceLastPacket() > RuntimeDropoutSeconds)
	{
		EnterError(FString::Printf(TEXT("Kh\u00F4ng c\u00F3 g\u00F3i m\u1EDBi trong h\u01A1n %.1f s."), RuntimeDropoutSeconds));
	}
}

// =========================================================================================
//  Log
// =========================================================================================

void ABridgeMode::AddLog(EBridgeLogSource Source, const FString& Text)
{
	FBridgeLogLine Line;
	Line.Source = Source;
	Line.Text = Text;
	Line.TimeSeconds = static_cast<float>(FPlatformTime::Seconds());

	LogLines.Add(Line);
	const int32 Limit = FMath::Max(50, MaxLogLines);
	if (LogLines.Num() > Limit)
	{
		LogLines.RemoveAt(0, LogLines.Num() - Limit, false);
	}

	switch (Source)
	{
	case EBridgeLogSource::Python:      UE_LOG(LogBridgeMode, Log,     TEXT("[PY] %s"),     *Text); break;
	case EBridgeLogSource::PythonError: UE_LOG(LogBridgeMode, Warning, TEXT("[PY-ERR] %s"), *Text); break;
	default:                            UE_LOG(LogBridgeMode, Log,     TEXT("[UE4] %s"),    *Text); break;
	}

	if (LogWidget)
	{
		LogWidget->AppendLine(Line);
	}
	OnLogAdded.Broadcast(Line);
}

// =========================================================================================
//  Editor: phan tich start_bridge.bat
// =========================================================================================

#if WITH_EDITOR
namespace BridgeModePrivate
{
	static bool SameModes(const TArray<FBridgeModeEntry>& A, const TArray<FBridgeModeEntry>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 i = 0; i < A.Num(); ++i)
		{
			if (A[i].ModeIndex != B[i].ModeIndex || A[i].Title != B[i].Title
				|| A[i].Executable != B[i].Executable || A[i].Arguments != B[i].Arguments
				|| A[i].bNeedsTlogPath != B[i].bNeedsTlogPath)
			{
				return false;
			}
		}
		return true;
	}
}
#endif

void ABridgeMode::RefreshModesFromBat()
{
#if WITH_EDITOR
	const FString BatPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), BatRelativePath);
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *BatPath))
	{
		UE_LOG(LogBridgeMode, Warning, TEXT("Khong doc duoc file .bat: %s"), *BatPath);
		return;
	}

	// 1) "echo [N] mo ta"                      -> tieu de cua mode N (co the co Tab sau chu echo)
	// 2) if "%BIEN%"=="N" goto NHAN            -> mode N chay doan co nhan NHAN (BIEN thuong la MODE)
	// 3) :NHAN                                 -> bat dau 1 khoi
	// 4) python ... (dong dau tien trong khoi) -> lenh that can chay
	// Cac dong chi danh cho cua so dong lenh (pause, cls, echo, set /p, goto...) deu bi bo qua.
	const FRegexPattern TitlePattern(TEXT("(?i)^\\s*echo\\s+\\[(\\d+)\\]\\s*(.*)$"));
const FRegexPattern GotoPattern(TEXT("(?i)^\\s*if\\s+\"%(\\w+)%\"\\s*==\\s*\"(\\d+)\"\\s+goto\\s+:?(\\w+)"));
const FRegexPattern LabelPattern(TEXT("(?i)^\\s*:(\\w+)\\s*$"));
const FRegexPattern PythonPattern(TEXT("(?i)^\\s*(python[\\w\\.]*)\\s+(.*)$"));

	TMap<int32, FString> Titles;               // so mode -> mo ta
	TArray<TPair<int32, FString>> ModeToLabel; // (so mode, nhan) theo thu tu xuat hien
	TMap<FString, int32> LabelLine;            // nhan (viet thuong) -> chi so dong

	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		{
			FRegexMatcher Matcher(TitlePattern, Lines[i]);
			if (Matcher.FindNext())
			{
				Titles.Add(FCString::Atoi(*Matcher.GetCaptureGroup(1)), BridgeModePrivate::CollapseSpaces(Matcher.GetCaptureGroup(2)));
			}
		}
		{
			FRegexMatcher Matcher(GotoPattern, Lines[i]);
			if (Matcher.FindNext())
			{
				ModeToLabel.Emplace(FCString::Atoi(*Matcher.GetCaptureGroup(2)), Matcher.GetCaptureGroup(3).ToLower());
			}
		}
		{
			FRegexMatcher Matcher(LabelPattern, Lines[i]);
			if (Matcher.FindNext())
			{
				LabelLine.Add(Matcher.GetCaptureGroup(1).ToLower(), i);
			}
		}
	}

	TArray<FBridgeModeEntry> NewModes;
	for (const TPair<int32, FString>& Pair : ModeToLabel)
	{
		const int32* StartLine = LabelLine.Find(Pair.Value);
		if (!StartLine)
		{
			continue;
		}

		for (int32 i = *StartLine + 1; i < Lines.Num(); ++i)
		{
			FRegexMatcher NextLabel(LabelPattern, Lines[i]);
			if (NextLabel.FindNext())
			{
				break; // het khoi
			}
			FRegexMatcher Python(PythonPattern, Lines[i]);
			if (Python.FindNext())
			{
				FBridgeModeEntry Entry;
				Entry.ModeIndex = Pair.Key;
				Entry.Title = Titles.Contains(Pair.Key) ? Titles[Pair.Key] : Pair.Value;
				Entry.Executable = Python.GetCaptureGroup(1);
				Entry.Arguments = Python.GetCaptureGroup(2).TrimStartAndEnd();
				Entry.bNeedsTlogPath = Entry.Arguments.Contains(TEXT("%user_path%"), ESearchCase::IgnoreCase);
				NewModes.Add(Entry);
				break;
			}
		}
	}

	NewModes.Sort([](const FBridgeModeEntry& A, const FBridgeModeEntry& B) { return A.ModeIndex < B.ModeIndex; });

	if (!BridgeModePrivate::SameModes(Modes, NewModes))
	{
		Modify();
		Modes = NewModes;
		UE_LOG(LogBridgeMode, Log, TEXT("Da doc %d mode tu %s"), Modes.Num(), *BatPath);
	}
#else
	UE_LOG(LogBridgeMode, Warning, TEXT("RefreshModesFromBat chi chay trong Editor."));
#endif
}

void ABridgeMode::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (MenuWidgetComp)
	{
		MenuWidgetComp->SetDrawSize(MenuDrawSize);
	}

#if WITH_EDITOR
	// Chi phan tich .bat o the gioi Editor (khong phai PIE / game) va khi duoc phep.
	UWorld* World = GetWorld();
	if (World && !World->IsGameWorld() && (bAutoRefreshOnConstruct || Modes.Num() == 0))
	{
		RefreshModesFromBat();
	}
#endif
}

#if WITH_EDITOR
void ABridgeMode::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	const FName Changed = PropertyChangedEvent.Property ? PropertyChangedEvent.Property->GetFName() : NAME_None;
	if (Changed == GET_MEMBER_NAME_CHECKED(ABridgeMode, BatRelativePath))
	{
		RefreshModesFromBat();
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(ABridgeMode, MenuDrawSize) && MenuWidgetComp)
	{
		MenuWidgetComp->SetDrawSize(MenuDrawSize);
	}
}
#endif
