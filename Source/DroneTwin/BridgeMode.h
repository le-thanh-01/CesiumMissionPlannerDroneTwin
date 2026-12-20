// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Co the xoa nguyen file neu khong dung nua
// (nho go cac doan "[CLAUDE-GENERATED]" trong DronePawn.h/.cpp va DroneTwin.Build.cs).
//
// BridgeMode.h
// Dieu khien che do Bridge ngay trong luc Play, thay cho viec chay start_bridge.bat ben ngoai.
//
// Thanh phan trong file:
//   - EBridgeUIState / EBridgeLogSource / FBridgeModeEntry / FBridgeLogLine : kieu du lieu dung chung
//   - UBridgeModeItemWidget : 1 thanh "mode" trong danh sach (so cap, dung cho UMG)
//   - UBridgeMenuWidget     : menu 3D (banner, icon trang thai, danh sach mode, thanh "Dung mode")
//   - UBridgeLogWidget      : bang log 2D (20% chieu rong, Z=3, nut bat/tat goc tren phai)
//   - ABridgeMode           : actor dieu phoi: doc mode tu start_bridge.bat (chi trong Editor),
//                             tao tien trinh Python, doc stdout qua pipe, xac minh goi MAVLink
//                             hai giai doan, xu ly phim F / + / - / Enter, hoat anh menu.
//
// Huong dan dung UMG Designer cho cac widget: xem brmodebp.txt (giao o luot sau).
// ========================================================================================

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "Engine/EngineTypes.h"        // FFilePath
#include "Fonts/SlateFontInfo.h"       // FSlateFontInfo (UPROPERTY trong UBridgeLogWidget)
#include "HAL/PlatformProcess.h"       // FProcHandle
#include "BridgeMode.generated.h"

class ADronePawn;
class APawn;
class APlayerController;
class UInputComponent;
class UWidget;
class UWidgetComponent;
class UTextBlock;
class UVerticalBox;
class UScrollBox;
class UButton;
class ABridgeMode;
class UBridgeMenuWidget;
class UBridgeLogWidget;

// ---------------------------------------------------------------------------------------
// Kieu du lieu dung chung
// ---------------------------------------------------------------------------------------

/** Trang thai hien thi cua Bridge Mode (dung cho banner va icon tron goc tren phai). */
UENUM(BlueprintType)
enum class EBridgeUIState : uint8
{
	Idle     UMETA(DisplayName = "Idle / Waiting"),
	Loading  UMETA(DisplayName = "Loading"),
	Active   UMETA(DisplayName = "OK / Active"),
	Error    UMETA(DisplayName = "Error")
};

/** Nguon cua 1 dong log: noi bo UE4 hay stdout/stderr cua script Python. */
UENUM(BlueprintType)
enum class EBridgeLogSource : uint8
{
	UE4          UMETA(DisplayName = "UE4"),
	Python       UMETA(DisplayName = "Python"),
	PythonError  UMETA(DisplayName = "Python (loi)")
};

/** Mot mode doc tu start_bridge.bat (chi phan tich trong Editor, luu vao actor). */
USTRUCT(BlueprintType)
struct FBridgeModeEntry
{
	GENERATED_BODY()

	/** So trong menu cua file .bat (vi du 1..4). Chi dung de hien thi "Mode N". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
		int32 ModeIndex = 0;

	/** Phan mo ta lay tu dong "echo [N] ..." trong file .bat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
		FString Title;

	/** Lenh thuc thi (vi du "python"). Co the ghi de bang ABridgeMode::PythonExecutableOverride. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
		FString Executable = TEXT("python");

	/** Tham so dong lenh, giu nguyen tu file .bat. Co the chua %user_path% (duong dan .tlog). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
		FString Arguments;

	/** true neu Arguments chua %user_path% => can nguoi dung chon file .tlog luc chay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
		bool bNeedsTlogPath = false;
};

/** Mot dong trong log panel. */
USTRUCT(BlueprintType)
struct FBridgeLogLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Bridge")
		EBridgeLogSource Source = EBridgeLogSource::UE4;

	UPROPERTY(BlueprintReadOnly, Category = "Bridge")
		FString Text;

	/** Thoi diem (giay, FPlatformTime::Seconds) luc dong log duoc tao. */
	UPROPERTY(BlueprintReadOnly, Category = "Bridge")
		float TimeSeconds = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBridgeStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBridgeLogAddedSignature, const FBridgeLogLine&, NewLine);

// ---------------------------------------------------------------------------------------
// Widget co so (C++). Bo cuc that su duoc dung trong UMG Designer (xem brmodebp.txt).
// Ten widget dat trong Designer PHAI trung ten bien ben duoi (BindWidget / BindWidgetOptional).
// ---------------------------------------------------------------------------------------

/** 1 thanh mode (hinh binh hanh cyber) trong danh sach. */
UCLASS(Abstract)
class DRONETWIN_API UBridgeModeItemWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Ten widget trong Designer: "TitleText". Hien thi "Khoi dong Mode N: ...". */
	UPROPERTY(BlueprintReadOnly, Category = "Bridge", meta = (BindWidgetOptional))
UTextBlock* TitleText = nullptr;

	void SetItemText(const FText& InText);

	/** Mac dinh C++ lam mo (opacity 0.4) khi bi khoa; Blueprint co the bo sung hieu ung (vien sang, mau). */
	void SetVisualState(bool bInFocused, bool bInDisabled);

	/** Hook cho Blueprint: highlight muc dang focus / lam mo muc bi khoa. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Bridge")
		void OnVisualStateChanged(bool bFocused, bool bDisabled);

private:
	bool bLastFocused = false;
	bool bLastDisabled = false;
	bool bStateInitialised = false;
};

/** Menu 3D: banner, icon trang thai, danh sach mode, thanh "Dung mode". */
UCLASS(Abstract)
class DRONETWIN_API UBridgeMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Ten trong Designer: "BannerText" - noi dung banner tren cung. */
	UPROPERTY(meta = (BindWidgetOptional))
		UTextBlock* BannerText = nullptr;

	/** Ten trong Designer: "StatusIcon" - icon tron goc tren phai (Blueprint doi hinh theo trang thai). */
	UPROPERTY(meta = (BindWidgetOptional))
		UWidget* StatusIcon = nullptr;

	/** Ten trong Designer: "ModeListBox" - VerticalBox chua cac UBridgeModeItemWidget (C++ tu tao). */
	UPROPERTY(meta = (BindWidgetOptional))
		UVerticalBox* ModeListBox = nullptr;

	/** Ten trong Designer: "StopBar" - thanh duoi cung (luon sang, luon chon duoc). */
	UPROPERTY(meta = (BindWidgetOptional))
		UWidget* StopBar = nullptr;

	/** Ten trong Designer: "StopBarText". */
	UPROPERTY(meta = (BindWidgetOptional))
		UTextBlock* StopBarText = nullptr;

	/** Widget Blueprint (con cua UBridgeModeItemWidget) dung cho moi dong mode. Gan trong WBP cua menu. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		TSubclassOf<UBridgeModeItemWidget> ModeItemClass;

	/** C++ goi 1 lan khi actor tao widget. */
	void Bind(ABridgeMode* InOwner);

	/** C++ goi moi khi trang thai / focus / danh sach mode doi. */
	void RefreshAll();

	/** Hook: doi icon tron (Idle/Loading/Active/Error) va hieu ung banner. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Bridge")
		void OnBridgeStateChanged(EBridgeUIState NewState, const FText& BannerMessage);

	/** Hook: thanh "Dung mode" dang duoc focus hay khong. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Bridge")
		void OnStopBarFocusChanged(bool bFocused);

private:
	void RebuildItems();

	UPROPERTY(Transient)
		ABridgeMode* Owner = nullptr;

	UPROPERTY(Transient)
		TArray<UBridgeModeItemWidget*> ModeItems;

	bool bLastStopFocused = false;
	bool bStopStateInitialised = false;
	bool bItemClassWarned = false;
};

/** Bang log 2D ben phai man hinh. */
UCLASS(Abstract)
class DRONETWIN_API UBridgeLogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Ten trong Designer: "LogPanel" - khung 20% chieu rong, nen toi 60% opacity. Bi an mac dinh. */
	UPROPERTY(meta = (BindWidgetOptional))
		UWidget* LogPanel = nullptr;

	/** Ten trong Designer: "LogScroll" - ScrollBox chua cac dong log (C++ tu them TextBlock). */
	UPROPERTY(meta = (BindWidgetOptional))
		UScrollBox* LogScroll = nullptr;

	/** Ten trong Designer: "ToggleButton" - nut goc tren phai man hinh. */
	UPROPERTY(meta = (BindWidgetOptional))
		UButton* ToggleButton = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log")
		int32 FontSize = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log")
		int32 MaxLines = 400;

	/** Mau cho [UE4]. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log")
		FLinearColor ColorUE4 = FLinearColor(0.f, 0.85f, 1.f, 1.f);

	/** Mau cho [PY]. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log")
		FLinearColor ColorPython = FLinearColor(0.75f, 1.f, 0.75f, 1.f);

	/** Mau cho [PY-ERR] (dong co dau hieu loi trong output cua Python). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log")
		FLinearColor ColorPythonError = FLinearColor(1.f, 0.3f, 0.3f, 1.f);

	void Bind(ABridgeMode* InOwner);
	void AppendLine(const FBridgeLogLine& Line);

	UFUNCTION(BlueprintCallable, Category = "Bridge|Log")
		void SetPanelVisible(bool bVisible);

	UFUNCTION(BlueprintPure, Category = "Bridge|Log")
		bool IsPanelVisible() const { return bPanelVisible; }

	/** Hook: bang log vua hien / an (Blueprint doi hinh nut, hoat anh...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Bridge")
		void OnPanelVisibilityChanged(bool bVisible);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
		void HandleToggleClicked();

	UPROPERTY(Transient)
		ABridgeMode* Owner = nullptr;

	bool bPanelVisible = false;
	bool bScrollPending = false;
};

// ---------------------------------------------------------------------------------------
// ABridgeMode
// ---------------------------------------------------------------------------------------

/**
 * Actor dat gan StartBase trong level. Khi nguoi choi dang possess BP_pilot va dung gan StartBase,
 * nhan F de mo menu 3D chon mode Bridge. Chon mode => tao tien trinh Python truc tiep
 * (FPlatformProcess::CreateProc) voi stdout/stderr qua pipe.
 */
UCLASS()
class DRONETWIN_API ABridgeMode : public AActor
{
	GENERATED_BODY()

public:
	ABridgeMode();

	// ----------------------------------------------------------------------------------
	// 1. Nguon mode (soft-code tu start_bridge.bat, chi phan tich trong Editor)
	// ----------------------------------------------------------------------------------

	/** Duong dan file .bat, tuong doi so voi thu muc project. Thu muc chua .bat = thu muc lam viec cua Python. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Modes")
		FString BatRelativePath = TEXT("Bridge/start_bridge.bat");

	/** true: tu phan tich lai .bat moi khi actor duoc construct trong Editor (ghi de chinh sua tay). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Modes")
		bool bAutoRefreshOnConstruct = true;

	/** Danh sach mode (duoc serialize vao level; khong phan tich .bat luc runtime). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Modes")
		TArray<FBridgeModeEntry> Modes;

	/** Neu khong rong: dung lenh nay thay cho "python" (vi du duong dan day du toi python.exe). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Modes")
		FString PythonExecutableOverride;

	/** Du phong cho mode can .tlog khi khong mo duoc hop thoai chon file cua he dieu hanh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Modes", meta = (FilePathFilter = "tlog"))
		FFilePath TlogPath;

	/** Nut trong Details: doc lai start_bridge.bat (chi chay trong Editor). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Bridge|Modes")
		void RefreshModesFromBat();

	// ----------------------------------------------------------------------------------
	// 2. Tham chieu va vung kich hoat
	// ----------------------------------------------------------------------------------

	/** Actor StartBase (asset /Game/StartBase, class StartBase_C). Bo trong => tu tim luc BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bridge|References")
		AActor* StartBase = nullptr;

	/** Drone dung de dem goi UDP. Bo trong => tu tim ADronePawn dau tien trong level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bridge|References")
		ADronePawn* DronePawn = nullptr;

	/** Neu gan: nhan dien pilot bang IsA(lop nay). Bo trong: moi ACharacter khong phai ADronePawn la pilot (BP_pilot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|References")
		TSubclassOf<APawn> PilotClassOverride;

	/** Ban kinh kich hoat = nua kich thuoc lon nhat cua bounds StartBase (theo X,Y) + gia tri nay (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Trigger", meta = (ClampMin = "0"))
		float TriggerPadding = 300.f;

	/** Hien dong chu "Nhan F de mo Bridge Mode" khi dung trong vung kich hoat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Trigger")
		bool bShowPrompt = true;

	/** Tu dong dong menu khi pilot roi vung kich hoat (tien trinh dang chay KHONG bi dung). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Trigger")
		bool bAutoCloseOnLeave = true;

	// ----------------------------------------------------------------------------------
	// 3. Menu 3D
	// ----------------------------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		UWidgetComponent* MenuWidgetComp = nullptr;

	/** Widget Blueprint (con cua UBridgeMenuWidget) cho menu 3D. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		TSubclassOf<UBridgeMenuWidget> MenuWidgetClass;

	/** Kich thuoc ve (pixel) cua UWidgetComponent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		FVector2D MenuDrawSize = FVector2D(1024.f, 640.f);

	/** He so ti le the gioi: kich thuoc that = MenuDrawSize * MenuScale (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu", meta = (ClampMin = "0.01"))
		float MenuScale = 0.25f;

	/** Khoang cach (cm) tinh tu mep bounds StartBase sang ben PHAI (theo huong nhin cua pilot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		float MenuRightOffset = 150.f;

	/** Do cao tam menu so voi tam bounds StartBase (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		float MenuHeightOffset = 150.f;

	/** Quang truot (cm) cua hieu ung Fade-In/Fade-Out Right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		float MenuSlideDistance = 120.f;

	/** Thoi gian (giay) cua hieu ung vao/ra. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu", meta = (ClampMin = "0.05"))
		float MenuAnimDuration = 0.35f;

	/** true: "+" di len, "-" di xuong. false: dao nguoc lai. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Menu")
		bool bPlusMovesUp = true;

	// ----------------------------------------------------------------------------------
	// 4. Xac minh goi MAVLink hai giai doan
	// ----------------------------------------------------------------------------------

	/** Giai doan 1: toi da bao nhieu giay (tu luc chay Python) cho goi hop le dau tien toi ADronePawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Verification", meta = (ClampMin = "1.0"))
		float InitTimeoutSeconds = 12.f;

	/** Giai doan 2: khong co goi moi qua so giay nay => loi. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Verification", meta = (ClampMin = "1.0"))
		float RuntimeDropoutSeconds = 5.f;

	// ----------------------------------------------------------------------------------
	// 5. Log
	// ----------------------------------------------------------------------------------

	/** Widget Blueprint (con cua UBridgeLogWidget) cho bang log 2D. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log")
		TSubclassOf<UBridgeLogWidget> LogWidgetClass;

	/** Z-Order khi AddToViewport. Mac dinh 3 de nam duoi cac HUD co Z > 3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log")
		int32 LogZOrder = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge|Log", meta = (ClampMin = "50"))
		int32 MaxLogLines = 500;

	UPROPERTY(BlueprintAssignable, Category = "Bridge")
		FBridgeStateChangedSignature OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Bridge")
		FBridgeLogAddedSignature OnLogAdded;

	// ----------------------------------------------------------------------------------
	// API cho UI / Blueprint
	// ----------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Bridge")
		void OpenMenu();

	UFUNCTION(BlueprintCallable, Category = "Bridge")
		void CloseMenu();

	UFUNCTION(BlueprintCallable, Category = "Bridge")
		void ToggleMenu();

	/** Yeu cau chay mode (chi so trong mang Modes). Viec chay that su xay ra o Tick ke tiep. */
	UFUNCTION(BlueprintCallable, Category = "Bridge")
		void RequestStartMode(int32 ModeArrayIndex);

	/** Dung tien trinh Python dang chay (neu co). */
	UFUNCTION(BlueprintCallable, Category = "Bridge")
		void StopMode();

	UFUNCTION(BlueprintPure, Category = "Bridge")
		EBridgeUIState GetUIState() const { return UIState; }

	UFUNCTION(BlueprintPure, Category = "Bridge")
		bool IsMenuOpen() const { return bMenuOpen; }

	/** true khi Mode 1..N bi khoa (dang Loading hoac Active). */
	UFUNCTION(BlueprintPure, Category = "Bridge")
		bool IsModesLocked() const { return UIState == EBridgeUIState::Loading || UIState == EBridgeUIState::Active; }

	/** Chi so muc dang focus: 0..N-1 la mode, N la thanh "Dung mode". */
	UFUNCTION(BlueprintPure, Category = "Bridge")
		int32 GetFocusIndex() const { return FocusIndex; }

	UFUNCTION(BlueprintPure, Category = "Bridge")
		FText GetBannerText() const;

	UFUNCTION(BlueprintPure, Category = "Bridge")
		FText GetModeItemText(int32 ModeArrayIndex) const;

	UFUNCTION(BlueprintPure, Category = "Bridge")
		FText GetStopBarText() const;

	const TArray<FBridgeModeEntry>& GetModes() const { return Modes; }
	const TArray<FBridgeLogLine>& GetLogLines() const { return LogLines; }

	/** Ghi 1 dong vao log panel + Output Log. */
	UFUNCTION(BlueprintCallable, Category = "Bridge")
		void AddLog(EBridgeLogSource Source, const FString& Text);

	// ----------------------------------------------------------------------------------
	// AActor
	// ----------------------------------------------------------------------------------
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginDestroy() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EMenuAnim : uint8 { Hidden, SlidingIn, Shown, SlidingOut };
	enum class EPendingKey : uint8 { None, Toggle, Plus, Minus, Confirm };
	enum class EPickResult : uint8 { Selected, Cancelled, Unavailable };

	// --- khoi tao ---
	void ResolveReferences();
	void EnsureControllerBound();
	void SetupInputComponents(APlayerController* PC);
	void CreateLogWidget(APlayerController* PC);
	APlayerController* GetLocalPC() const;

	// --- vung kich hoat / pilot ---
	bool IsPilotPawn(const APawn* Pawn) const;
	void GetAnchor(FVector& OutOrigin, float& OutRadius) const;
	void UpdatePilotAndZone();
	void DrawPrompt() const;

	// --- phim (chi dat co, xu ly o Tick de tranh tai nhap khi dang xu ly input) ---
	void HandleKeyF();
	void HandleMenuPlus();
	void HandleMenuMinus();
	void HandleMenuEnter();
	void ProcessPendingKey();
	void MoveFocus(int32 Direction);
	void ClampFocus();

	// --- menu 3D ---
	void ComputeMenuPlacement();
	void UpdateMenuAnimation(float DeltaSeconds);

	// --- chay / dung / xac minh tien trinh ---
	void ProcessPendingStart();
	EPickResult PickTlogFile(FString& OutPath);
	bool ResolveTlogFromProperty(FString& OutPath);
	void LaunchMode(int32 ModeArrayIndex, const FString& TlogFile);
	void KillProcess();
	void PumpProcessOutput(bool bFlushPartialLine);
	void ProcessOutputLine(const FString& Line);
	void UpdateVerification();
	void EnterError(const FString& Reason);
	void FinishNormally();
	void SetUIState(EBridgeUIState NewState);
	void NotifyUI();
	void UpdateArmUnblock();

	// --- trang thai ---
	EBridgeUIState UIState = EBridgeUIState::Idle;
	FString LastIdleMessage;
	int32 FocusIndex = 0;
	int32 RunningModeArrayIndex = INDEX_NONE;
	int32 PendingStartIndex = INDEX_NONE;
	TArray<EPendingKey> PendingKeys;

	bool bMenuOpen = false;
	bool bPilotPossessed = false;
	bool bPilotInZone = false;
	bool bArmUnblockPending = false;
	bool bStalledPromptSeen = false;

	EMenuAnim MenuAnim = EMenuAnim::Hidden;
	float AnimAlpha = 0.f;
	FVector MenuFinalLocation = FVector::ZeroVector;
	FVector MenuRightVector = FVector::RightVector;
	FRotator MenuLastRotation = FRotator::ZeroRotator;

	// --- tien trinh Python ---
	FProcHandle ProcHandle;
	void* PipeRead = nullptr;
	void* PipeWrite = nullptr;
	uint32 ProcessId = 0;
	TArray<uint8> PipeBuffer;
	double ModeStartTime = 0.0;
	uint32 BaselinePacketCount = 0;
	FString LastTlogDir;

	// --- UI / input ---
	UPROPERTY(Transient)
		UBridgeMenuWidget* MenuWidget = nullptr;

	UPROPERTY(Transient)
		UBridgeLogWidget* LogWidget = nullptr;

	UPROPERTY(Transient)
		UInputComponent* KeyInputComponent = nullptr;

	UPROPERTY(Transient)
		UInputComponent* MenuInputComponent = nullptr;

	UPROPERTY(Transient)
		APlayerController* BoundController = nullptr;

	UPROPERTY(Transient)
		TArray<FBridgeLogLine> LogLines;
};
