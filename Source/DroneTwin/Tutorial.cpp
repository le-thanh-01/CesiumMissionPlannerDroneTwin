// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Xem chu thich dau Tutorial.h.
//
// Tutorial.cpp
// Luu y ma hoa: moi chu Viet trong file nay duoc viet duoi dang ma thoat \uXXXX de file la ASCII
// thuan, khong phu thuoc vao viec MSVC doc file la UTF-8 hay ANSI (giong BridgeMode.cpp, SwampDrone.cpp).
// ========================================================================================

#include "Tutorial.h"

#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogTutorial, Log, All);

namespace TutorialPrivate
{
	static FSlateFontInfo Font(int32 Size, const char* Typeface = "Regular")
	{
		return FCoreStyle::GetDefaultFontStyle(FName(Typeface), Size);
	}

	static FText Txt(const TCHAR* Text)
	{
		return FText::FromString(FString(Text));
	}

	/**
	 * Widget goc cua overlay: giu focus ban phim de bat phim mui ten, Enter, S/Esc.
	 * (Input mode UI-only: phim chi toi Slate, khong toi game.)
	 */
	class STutorialRoot : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(STutorialRoot) {}
			SLATE_DEFAULT_SLOT(FArguments, Content)
			SLATE_EVENT(FSimpleDelegate, OnNext)
			SLATE_EVENT(FSimpleDelegate, OnBack)
			SLATE_EVENT(FSimpleDelegate, OnSkip)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			OnNext = InArgs._OnNext;
			OnBack = InArgs._OnBack;
			OnSkip = InArgs._OnSkip;
			ChildSlot
			[
				InArgs._Content.Widget
			];
		}

		virtual bool SupportsKeyboardFocus() const override { return true; }

		virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
		{
			const FKey Key = InKeyEvent.GetKey();
			if (InKeyEvent.IsRepeat())
			{
				return FReply::Handled();
			}
			if (Key == EKeys::Right || Key == EKeys::Enter || Key == EKeys::PageDown)
			{
				OnNext.ExecuteIfBound();
				return FReply::Handled();
			}
			if (Key == EKeys::Left || Key == EKeys::PageUp)
			{
				OnBack.ExecuteIfBound();
				return FReply::Handled();
			}
			// Trong PIE, Esc mac dinh KET THUC phien Play cua Editor => dung them phim S de bo qua.
			if (Key == EKeys::Escape || Key == EKeys::S)
			{
				OnSkip.ExecuteIfBound();
				return FReply::Handled();
			}
			return FReply::Unhandled();
		}

	private:
		FSimpleDelegate OnNext;
		FSimpleDelegate OnBack;
		FSimpleDelegate OnSkip;
	};
}

// =========================================================================================
//  ATutorialManager - khoi tao
// =========================================================================================

ATutorialManager::ATutorialManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	ReopenKey = EKeys::F1;
	FillDefaultSteps();
}

void ATutorialManager::FillDefaultSteps()
{
	Steps.Reset();

	Steps.Add(FTutorialStep(
		TEXT("Chu\u1EA9n b\u1ECB Mission Planner / SITL"),
		TEXT("1. M\u1EDF Mission Planner \u2192 tab SIMULATION \u2192 ch\u1ECDn Multirotor \u0111\u1EC3 ch\u1EA1y ArduCopter SITL. \u0110\u1EE3i Mission Planner k\u1EBFt n\u1ED1i xong. ")
		TEXT("(Mission Planner gi\u1EEF c\u1ED5ng TCP 5760; c\u1EA7u n\u1ED1i c\u1EE7a d\u1EF1 \u00E1n \u0111\u1ECDc song song qua TCP 5763.)\n\n")
		TEXT("2. D\u00F9ng drone th\u1EADt: k\u1EBFt n\u1ED1i drone v\u1EDBi Mission Planner, sau \u0111\u00F3 chuy\u1EC3n ti\u1EBFp MAVLink (UDP) t\u1EEB Mission Planner t\u1EDBi ")
		TEXT("127.0.0.1:14551 (Ctrl + F \u2192 MAVLink) \u0111\u1EC3 mode [3] c\u1EE7a Bridge Mode nh\u1EADn \u0111\u01B0\u1EE3c d\u1EEF li\u1EC7u.\n\n")
		TEXT("3. C\u1ED5ng c\u1EE7a h\u1EC7 th\u1ED1ng:\n")
		TEXT("   - MainDrone: nh\u1EADn telemetry \u1EDF UDP 14560, g\u1EEDi l\u1EC7nh v\u1EC1 c\u1EA7u n\u1ED1i \u1EDF UDP 14561.\n")
		TEXT("   - SwampDrone s\u1ED1 k: nh\u1EADn telemetry \u1EDF UDP 14570 + (k - 1), t\u1EE9c 14570, 14571, ... (t\u1ED1i \u0111a 14580).\n\n")
		TEXT("4. M\u1ED7i SwampDrone c\u1EA7n m\u1ED9t c\u1EA7u n\u1ED1i ri\u00EAng: ch\u1EA1y Bridge/start_bridge.bat \u1EDE NGO\u00C0I GAME, ch\u1ECDn [4], nh\u1EADp c\u1ED5ng 14570 - 14580 ")
		TEXT("(14570 = SwampDrone 1, 14571 = SwampDrone 2, ...). M\u1ED7i c\u1EEDa s\u1ED5 l\u1EC7nh ch\u1EC9 gi\u00E1m s\u00E1t M\u1ED8T c\u1ED5ng; mu\u1ED1n th\u00EAm drone h\u00E3y m\u1EDF th\u00EAm c\u1EEDa s\u1ED5.\n")
		TEXT("   Trong menu Bridge Mode trong game, h\u00E3y b\u1ECF qua m\u1EE5c SwampDrone: m\u1EE5c n\u00E0y ch\u1EC9 ch\u1EA1y b\u1EB1ng start_bridge.bat ngo\u00E0i game.")));

	Steps.Add(FTutorialStep(
		TEXT("M\u1EDF menu Bridge Mode t\u1EA1i StartBase"),
		TEXT("1. \u0110i\u1EC1u khi\u1EC3n Pilot (BP_pilot): I / K / J / L (ho\u1EB7c D-Pad) \u0111\u1EC3 \u0111i, chu\u1ED9t \u0111\u1EC3 xoay nh\u00ECn. \u0110i t\u1EDBi StartBase.\n\n")
		TEXT("2. Khi hi\u1EC7n d\u00F2ng \"Nh\u1EA5n [F] \u0111\u1EC3 m\u1EDF menu Bridge Mode\", b\u1EA5m F: menu 3D xu\u1EA5t hi\u1EC7n b\u00EAn ph\u1EA3i StartBase.\n\n")
		TEXT("3. Ch\u1ECDn mode: + / - (h\u00E0ng ph\u00EDm ch\u00EDnh ho\u1EB7c Numpad) \u0111\u1EC3 l\u00EAn / xu\u1ED1ng, Enter \u0111\u1EC3 kh\u1EDFi \u0111\u1ED9ng. C\u00E1c mode l\u1EA5y t\u1EEB start_bridge.bat:\n")
		TEXT("   [1] Demo (kh\u00F4ng c\u1EA7n Mission Planner)  |  [2] SITL  |  [3] Drone th\u1EADt  |  [5] Ch\u1EA1y file log .tlog (h\u1ED9p tho\u1EA1i ch\u1ECDn t\u1EC7p hi\u1EC7n ra).\n\n")
		TEXT("4. Banner v\u00E0 bi\u1EC3u t\u01B0\u1EE3ng tr\u00F2n ph\u00EDa tr\u00EAn cho bi\u1EBFt tr\u1EA1ng th\u00E1i: \u0111ang kh\u1EDFi \u0111\u1ED9ng (ch\u1EDD g\u00F3i d\u1EEF li\u1EC7u \u0111\u1EA7u ti\u00EAn, t\u1ED1i \u0111a kho\u1EA3ng 12 gi\u00E2y) \u2192 ")
		TEXT("\u0111ang ho\u1EA1t \u0111\u1ED9ng. N\u1EBFu l\u1ED7i, banner b\u00E1o xem th\u00F4ng tin trong log.\n\n")
		TEXT("5. Xem log: n\u00FAt LOG \u1EDF g\u00F3c tr\u00EAn b\u00EAn ph\u1EA3i m\u00E0n h\u00ECnh (c\u1EA7n th\u1EA3 chu\u1ED9t b\u1EB1ng Shift + F1). D\u00F2ng [UE4] l\u00E0 th\u00F4ng b\u00E1o n\u1ED9i b\u1ED9, ")
		TEXT("[PY] l\u00E0 \u0111\u1EA7u ra c\u1EE7a script Python.\n\n")
		TEXT("6. D\u1EEBng mode: ch\u1ECDn thanh d\u01B0\u1EDBi c\u00F9ng \"D\u1EEBng Mode \u0111ang ch\u1EA1y...\" r\u1ED3i b\u1EA5m Enter. N\u1EBFu kh\u00F4ng c\u00F3 mode n\u00E0o \u0111ang ch\u1EA1y, thanh n\u00E0y s\u1EBD ")
		TEXT("\u0111\u00F3ng menu (b\u1EA5m F c\u0169ng \u0111\u00F3ng \u0111\u01B0\u1EE3c menu).")));

	Steps.Add(FTutorialStep(
		TEXT("\u0110i\u1EC1u khi\u1EC3n MainDrone"),
		TEXT("1. B\u1EA5m Tab (ho\u1EB7c LB tr\u00EAn tay c\u1EA7m) \u0111\u1EC3 chuy\u1EC3n gi\u1EEFa Pilot v\u00E0 MainDrone.\n\n")
		TEXT("2. B\u00E0n ph\u00EDm: W / S = ga (Throttle), A / D = Yaw, \u2191 / \u2193 = Pitch, \u2190 / \u2192 = Roll.\n\n")
		TEXT("3. Arm / Disarm: Enter = Arm, Backspace = Disarm (tay c\u1EA7m: Start = Arm, Back = Disarm). C\u1EA7n Arm tr\u01B0\u1EDBc khi t\u0103ng ga, ")
		TEXT("v\u00E0 Bridge Mode ph\u1EA3i \u0111ang ho\u1EA1t \u0111\u1ED9ng.\n\n")
		TEXT("4. \u0110\u1ED5i ch\u1EBF \u0111\u1ED9 bay b\u1EB1ng ph\u00EDm 1 \u0111\u1EBFn 6: STABILIZE, ALT_HOLD, LOITER, GUIDED, RTL, LAND.\n\n")
		TEXT("5. Camera: V = \u0111\u1ED5i TPV / FPV, F = \u0111\u01B0a camera FPV v\u1EC1 ph\u00EDa tr\u01B0\u1EDBc, chu\u1ED9t (ho\u1EB7c Y / B / A / X) = xoay camera khi \u1EDF FPV, ")
		TEXT("M = \u0111\u1ED5i m\u00F4 h\u00ECnh drone (ch\u1EC9 khi \u0111\u00E3 Disarm).\n\n")
		TEXT("6. Tay c\u1EA7m: stick tr\u00E1i = ga + yaw, stick ph\u1EA3i = pitch + roll, RB = \u0111\u1ED5i TPV / FPV, R3 = \u0111\u01B0a camera FPV v\u1EC1 ph\u00EDa tr\u01B0\u1EDBc.\n\n")
		TEXT("7. Ctrl + F (ho\u1EB7c LT) b\u1EADt / t\u1EAFt c\u1ED9t s\u00E1ng \u0111\u1EC3 t\u00ECm v\u1ECB tr\u00ED MainDrone.")));

	Steps.Add(FTutorialStep(
		TEXT("SwampDrone v\u00E0 Workbench"),
		TEXT("1. D\u00F9ng Pilot \u0111i t\u1EDBi BP_WorkBench (trong kho\u1EA3ng 4 m quanh b\u00E0n) r\u1ED3i b\u1EA5m F \u0111\u1EC3 m\u1EDF menu c\u1EA5u h\u00ECnh SwampDrone.\n\n")
		TEXT("2. Trang 1 (T\u1ED5ng quan): b\u1EADt / t\u1EAFt SwampDrone, ch\u1ECDn s\u1ED1 l\u01B0\u1EE3ng N, x\u00F3a t\u1EEBng drone ho\u1EB7c x\u00F3a t\u1EA5t c\u1EA3, r\u1ED3i b\u1EA5m Save. ")
		TEXT("D\u00F9ng Prev / Next \u0111\u1EC3 sang trang c\u1EA5u h\u00ECnh t\u1EEBng drone.\n\n")
		TEXT("3. Trang 2 \u0111\u1EBFn N+1: ch\u1ECDn mesh khung v\u00E0 \u0111\u1ED9ng c\u01A1 (\u1EA3nh xem tr\u01B0\u1EDBc c\u1EADp nh\u1EADt ngay khi \u0111\u1ED5i l\u1EF1a ch\u1ECDn), kho\u1EA3ng c\u00E1ch v\u00E0 \u0111\u1ED9 cao camera, ")
		TEXT("t\u1ED1c \u0111\u1ED9 n\u1ED9i suy, yaw offset, c\u1ED9t s\u00E1ng v\u00E0 c\u00E1c th\u00F4ng s\u1ED1 kh\u00E1c.\n\n")
		TEXT("4. Save: t\u1EA1o ho\u1EB7c c\u1EADp nh\u1EADt SwampDrone quanh BP_SwampBase, g\u00E1n c\u1ED5ng UDP (14570 + s\u1ED1 th\u1EE9 t\u1EF1 - 1) v\u00E0 m\u1ED9t m\u00E0u c\u1ED9t s\u00E1ng ri\u00EAng cho ")
		TEXT("m\u1ED7i drone. X\u00F3a m\u1ED9t drone s\u1EBD t\u1EF1 \u0111\u00E1nh s\u1ED1 l\u1EA1i c\u00E1c drone c\u00F2n l\u1EA1i (k\u00E8m c\u1ED5ng v\u00E0 m\u00E0u).\n\n")
		TEXT("5. Quan s\u00E1t: b\u1EA5m , (ph\u1EA9y) ho\u1EB7c . (ch\u1EA5m) \u0111\u1EC3 chuy\u1EC3n camera qua SwampDrone 1, 2, ... MainDrone v\u1EABn \u0111i\u1EC1u khi\u1EC3n \u0111\u01B0\u1EE3c, Pilot \u0111\u1EE9ng y\u00EAn. ")
		TEXT("B\u1EA5m Tab (ho\u1EB7c LB) \u0111\u1EC3 v\u1EC1 l\u1EA1i camera MainDrone.\n\n")
		TEXT("6. M\u1ED7i SwampDrone ch\u1EC9 nh\u1EADn d\u1EEF li\u1EC7u khi c\u1EA7u n\u1ED1i t\u01B0\u01A1ng \u1EE9ng \u0111ang ch\u1EA1y (xem B\u01B0\u1EDBc 1). Menu t\u1EF1 \u0111\u00F3ng n\u1EBFu b\u1EA1n r\u1EDDi b\u00E0n ho\u1EB7c b\u1EA5m Tab.")));

	Steps.Add(FTutorialStep(
		TEXT("S\u1EB5n s\u00E0ng bay"),
		TEXT("- G\u00F3c d\u01B0\u1EDBi b\u00EAn tr\u00E1i m\u00E0n h\u00ECnh lu\u00F4n cho bi\u1EBFt camera \u0111ang xem ai: Pilot, MainDrone, SwampDrone 1, 2, ...\n\n")
		TEXT("- Shift + / (ho\u1EB7c nh\u1EA5n Left Stick - L3) b\u1EADt / t\u1EAFt b\u1EA3ng h\u01B0\u1EDBng d\u1EABn ph\u00EDm; trong b\u1EA3ng: Q = b\u00E0n ph\u00EDm, E = tay c\u1EA7m.\n\n")
		TEXT("- Shift + F1 th\u1EA3 / \u1EA9n chu\u1ED9t (c\u1EA7n khi mu\u1ED1n b\u1EA5m n\u00FAt LOG).\n\n")
		TEXT("- M\u1EDF l\u1EA1i h\u01B0\u1EDBng d\u1EABn n\u00E0y b\u1EA5t c\u1EE9 l\u00FAc n\u00E0o b\u1EB1ng ph\u00EDm F1.\n\n")
		TEXT("Th\u1EE9 t\u1EF1 g\u1EE3i \u00FD: Mission Planner (SITL) \u2192 Bridge Mode \u1EDF StartBase \u2192 Tab sang MainDrone \u2192 Arm v\u00E0 bay \u2192 ")
		TEXT("(t\u00F9y ch\u1ECDn) t\u1EA1o SwampDrone \u1EDF workbench.")));
}
APlayerController* ATutorialManager::GetLocalPC() const
{
	return UGameplayStatics::GetPlayerController(this, 0);
}

// =========================================================================================
//  Vong doi
// =========================================================================================

void ATutorialManager::BeginPlay()
{
	Super::BeginPlay();

	if (Steps.Num() == 0)
	{
		FillDefaultSteps();
	}
	BindReopenKey();

	if (bShowOnBeginPlay)
	{
		OpenTutorial();
	}
	else
	{
		// Che do phat trien: coi nhu da xong ngay de wd_help hien binh thuong.
		UE_LOG(LogTutorial, Log, TEXT("Tutorial: bShowOnBeginPlay = false => coi nhu da xong, phat OnTutorialClosed(false)."));
		bFinished = true;
		bLastClosedSkipped = false;
		OnTutorialClosed.Broadcast(false);
	}
}

void ATutorialManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Don dep im lang (khong phat su kien): go widget va tra lai input mode neu dang mo.
	if (bOpen)
	{
		if (GEngine && GEngine->GameViewport && RootWidget.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
		}
		RootWidget.Reset();
		BodyScroll.Reset();
		bOpen = false;
		RestoreGameInputMode();
	}
	if (BoundController && KeyInputComponent)
	{
		BoundController->PopInputComponent(KeyInputComponent);
	}
	BoundController = nullptr;
	Super::EndPlay(EndPlayReason);
}

bool ATutorialManager::IsTutorialActive() const
{
	// Tinh tu thuoc tinh nen dung duoc ca khi Level Blueprint chay BeginPlay TRUOC actor nay.
	return bOpen || bPendingOpen || (bShowOnBeginPlay && !bFinished);
}

bool ATutorialManager::IsTutorialCompletedOrSkipped() const
{
	return bFinished || !bShowOnBeginPlay;
}

void ATutorialManager::BindReopenKey()
{
	APlayerController* PC = GetLocalPC();
	if (!PC || BoundController || !ReopenKey.IsValid())
	{
		return;
	}
	BoundController = PC;

	KeyInputComponent = NewObject<UInputComponent>(this, UInputComponent::StaticClass(), TEXT("TutorialKeyInput"));
	KeyInputComponent->Priority = 150;
	KeyInputComponent->bBlockInput = false;
	FInputKeyBinding& Binding = KeyInputComponent->BindKey(ReopenKey, IE_Pressed, this, &ATutorialManager::HandleReopenKey);
	Binding.bConsumeInput = false;
	PC->PushInputComponent(KeyInputComponent);
}

void ATutorialManager::HandleReopenKey()
{
	// Mo o Tick ke tiep (khong doi input mode ngay trong luc dang xu ly input).
	bPendingReopenKey = true;
}

void ATutorialManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!BoundController)
	{
		BindReopenKey();
	}

	if (bPendingOpen && TryOpenNow())
	{
		bPendingOpen = false;
	}

	if (bPendingReopenKey)
	{
		bPendingReopenKey = false;
		if (bAllowReopenKey && !bOpen && !bPendingOpen)
		{
			OpenTutorial();
		}
	}

	if (bPendingClose)
	{
		bPendingClose = false;
		CloseTutorial(bPendingCloseSkipped);
	}
}

// =========================================================================================
//  Mo / dong
// =========================================================================================

void ATutorialManager::OpenTutorial()
{
	if (bOpen)
	{
		return;
	}
	StepIndex = 0;
	if (!TryOpenNow())
	{
		bPendingOpen = true;   // chua co PlayerController / viewport: thu lai o Tick
	}
}

bool ATutorialManager::TryOpenNow()
{
	APlayerController* PC = GetLocalPC();
	if (!PC || !GEngine || !GEngine->GameViewport)
	{
		return false;
	}
	if (Steps.Num() == 0)
	{
		FillDefaultSteps();
	}

	StepIndex = 0;
	RootWidget = BuildRoot();
	GEngine->GameViewport->AddViewportWidgetContent(RootWidget.ToSharedRef(), ZOrder);
	ApplyUiInputMode(PC);
	bOpen = true;
	return true;
}

void ATutorialManager::CloseTutorial(bool bSkipped)
{
	if (!bOpen && !bPendingOpen)
	{
		return;
	}
	bPendingOpen = false;

	if (bOpen)
	{
		if (GEngine && GEngine->GameViewport && RootWidget.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
		}
		RootWidget.Reset();
		BodyScroll.Reset();
		bOpen = false;
		RestoreGameInputMode();
	}

	bLastClosedSkipped = bSkipped;
	const bool bFirstClose = !bFinished;
	bFinished = true;
	if (bFirstClose || bBroadcastOnReopenClose)
	{
		OnTutorialClosed.Broadcast(bSkipped);
	}
}

void ATutorialManager::ApplyUiInputMode(APlayerController* PC)
{
	bPrevShowCursor = PC->bShowMouseCursor;
	PC->bShowMouseCursor = true;

	// UI-only: phim chi toi Slate => khong ARM MainDrone, khong di chuyen Pilot, khong mo menu F / Tab / Enter / , / . ...
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(RootWidget);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);

	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	bIgnoreInputApplied = true;

	// Phim dang giu luc mo (vi du W) khong duoc "ket" sang game.
	PC->FlushPressedKeys();
}

void ATutorialManager::RestoreGameInputMode()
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
	// Su kien nha phim bi Slate nuot: xoa trang thai "dang nhan" de binding F / Tab / Enter hoat dong lai dung.
	PC->FlushPressedKeys();
}

void ATutorialManager::GoToStep(int32 NewIndex)
{
	StepIndex = FMath::Clamp(NewIndex, 0, FMath::Max(0, Steps.Num() - 1));
	if (BodyScroll.IsValid())
	{
		BodyScroll->ScrollToStart();
	}
}

void ATutorialManager::GoNext()
{
	if (StepIndex >= Steps.Num() - 1)
	{
		// Buoc cuoi: "Hoan thanh". Dong o Tick ke tiep.
		bPendingClose = true;
		bPendingCloseSkipped = false;
		return;
	}
	GoToStep(StepIndex + 1);
}

void ATutorialManager::GoBack()
{
	GoToStep(StepIndex - 1);
}

// =========================================================================================
//  Giao dien Slate 2D
// =========================================================================================

TSharedRef<SWidget> ATutorialManager::BuildRoot()
{
	using namespace TutorialPrivate;

	const FSlateBrush* WhiteBox = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	return SNew(STutorialRoot)
		.OnNext(FSimpleDelegate::CreateLambda([this]() { GoNext(); }))
		.OnBack(FSimpleDelegate::CreateLambda([this]() { GoBack(); }))
		.OnSkip(FSimpleDelegate::CreateLambda([this]() { bPendingClose = true; bPendingCloseSkipped = true; }))
		[
			SNew(SOverlay)
			// Lop nen: toan man hinh, toi ban trong suot (BackdropColor), van nhin thay canh phia sau.
			+ SOverlay::Slot()
			[
				SNew(SBorder)
				.Padding(0.f)
				.BorderImage(WhiteBox)
				.BorderBackgroundColor_Lambda([this]() { return BackdropColor; })
			]
			// Lop panel: giua man hinh. DPI scaler chi bao panel de nen van phu kin man hinh.
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SDPIScaler)
				.DPIScale_Lambda([this]() { return UIScale; })
				[
					BuildPanel()
				]
			]
		];
}

TSharedRef<SWidget> ATutorialManager::BuildPanel()
{
	using namespace TutorialPrivate;

	const FSlateBrush* WhiteBox = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FLinearColor Accent = AccentColor;
	const FLinearColor TextColor(0.82f, 0.95f, 1.f, 1.f);

	// Thanh tien do: moi buoc mot vach, vach da toi sang mau nhan.
	TSharedRef<SHorizontalBox> Progress = SNew(SHorizontalBox);
	for (int32 i = 0; i < Steps.Num(); ++i)
	{
		Progress->AddSlot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
		[
			SNew(SBox).WidthOverride(40.f).HeightOverride(5.f)
			[
				SNew(SBorder)
				.Padding(0.f)
				.BorderImage(WhiteBox)
				.BorderBackgroundColor_Lambda([this, i, Accent]()
				{
					return (i <= StepIndex) ? Accent : FLinearColor(0.22f, 0.28f, 0.33f, 1.f);
				})
			]
		];
	}

	return SNew(SBox)
		.WidthOverride(PanelSize.X)
		.HeightOverride(PanelSize.Y)
		[
			SNew(SBorder)
			.Padding(0.f)
			.BorderImage(WhiteBox)
			.BorderBackgroundColor_Lambda([this]() { return PanelColor; })
			[
				SNew(SVerticalBox)
				// Vach nhan phia tren
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(4.f)
					[
						SNew(SBorder).Padding(0.f).BorderImage(WhiteBox).BorderBackgroundColor(Accent)
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(36.f, 22.f, 36.f, 20.f)
				[
					SNew(SVerticalBox)
					// Dong "BUOC n/N" + thanh tien do
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(Font(15, "Bold"))
							.ColorAndOpacity(FSlateColor(Accent))
							.Text_Lambda([this]()
							{
								return FText::FromString(FString::Printf(TEXT("B\u01AF\u1EDAC %d/%d"), StepIndex + 1, Steps.Num()));
							})
						]
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNullWidget::NullWidget
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							Progress
						]
					]
					// Tieu de
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.AutoWrapText(true)
						.Font(Font(TitleFontSize, "Bold"))
						.ColorAndOpacity(FSlateColor(FLinearColor::White))
						.Text_Lambda([this]()
						{
							return Steps.IsValidIndex(StepIndex) ? FText::FromString(Steps[StepIndex].Title) : FText::GetEmpty();
						})
					]
					// Duong ke
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 12.f)
					[
						SNew(SBox).HeightOverride(2.f)
						[
							SNew(SBorder).Padding(0.f).BorderImage(WhiteBox)
							.BorderBackgroundColor(FLinearColor(Accent.R, Accent.G, Accent.B, 0.45f))
						]
					]
					// Noi dung (cuon duoc khi dai)
					+ SVerticalBox::Slot().FillHeight(1.f)
					[
						SAssignNew(BodyScroll, SScrollBox)
						+ SScrollBox::Slot().Padding(0.f, 0.f, 12.f, 0.f)
						[
							SNew(STextBlock)
							.AutoWrapText(true)
							.Font(Font(BodyFontSize))
							.LineHeightPercentage(1.12f)
							.ColorAndOpacity(FSlateColor(TextColor))
							.Text_Lambda([this]()
							{
								return Steps.IsValidIndex(StepIndex) ? FText::FromString(Steps[StepIndex].Body) : FText::GetEmpty();
							})
						]
					]
					// Goi y phim
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 8.f)
					[
						SNew(STextBlock)
						.AutoWrapText(true)
						.Font(Font(13))
						.ColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.65f, 0.72f, 1.f)))
						.Text_Lambda([this]()
						{
							return FText::FromString(FString::Printf(
								TEXT("\u2190 \u2192 ho\u1EB7c Enter: chuy\u1EC3n b\u01B0\u1EDBc   |   S (ho\u1EB7c Esc): b\u1ECF qua   |   M\u1EDF l\u1EA1i h\u01B0\u1EDBng d\u1EABn: %s"),
								*ReopenKey.GetDisplayName().ToString()));
						})
					]
					// Nut dieu khien
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SButton)
							.IsFocusable(false)
							.ButtonColorAndOpacity(FLinearColor(0.35f, 0.15f, 0.15f, 1.f))
							.OnClicked_Lambda([this]()
							{
								bPendingClose = true;
								bPendingCloseSkipped = true;
								return FReply::Handled();
							})
							[
								SNew(STextBlock).Text(Txt(TEXT("B\u1ECF qua"))).Font(Font(16)).ColorAndOpacity(FSlateColor(FLinearColor::White))
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNullWidget::NullWidget
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
						[
							SNew(SButton)
							.IsFocusable(false)
							.IsEnabled_Lambda([this]() { return StepIndex > 0; })
							.OnClicked_Lambda([this]() { GoBack(); return FReply::Handled(); })
							[
								SNew(STextBlock).Text(Txt(TEXT("Quay l\u1EA1i"))).Font(Font(16)).ColorAndOpacity(FSlateColor(FLinearColor::White))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SButton)
							.IsFocusable(false)
							.ButtonColorAndOpacity(FLinearColor(0.f, 0.5f, 0.6f, 1.f))
							.OnClicked_Lambda([this]() { GoNext(); return FReply::Handled(); })
							[
								SNew(STextBlock)
								.Font(Font(16, "Bold"))
								.ColorAndOpacity(FSlateColor(FLinearColor::White))
								.Text_Lambda([this]()
								{
									return Txt((StepIndex >= Steps.Num() - 1) ? TEXT("Ho\u00E0n th\u00E0nh") : TEXT("Ti\u1EBFp theo"));
								})
							]
						]
					]
				]
			]
		];
}
