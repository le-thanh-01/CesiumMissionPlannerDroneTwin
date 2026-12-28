// [CLAUDE-GENERATED] =====================================================================
// File nay duoc tao boi Claude (Anthropic) theo yeu cau cua nhom DroneTwin.
// Khong thuoc ma nguon goc cua du an. Co the xoa nguyen file neu khong dung nua.
//
// Tutorial.h
//   ATutorialManager : dat 1 actor trong level (OriginMap). Khi bam Play, hien huong dan tung buoc
//   (2D, Slate thuan, Z-Order 20) tren nen toi ban trong suot. Trong luc hien:
//     - input mode UI-only, hien con tro chuot, chan di chuyen/nhin => khong co thao tac game nao bi kich hoat;
//     - khi dong (Hoan thanh hoac Bo qua) khoi phuc GameOnly + con tro cu + FlushPressedKeys.
//   Cong khai cho Level Blueprint de chan wd_help cho den khi huong dan ket thuc:
//     OnTutorialClosed(bool bWasSkipped), IsTutorialActive(), IsTutorialCompletedOrSkipped().
//
//   Noi dung 5 buoc la TArray<FTutorialStep> EditAnywhere (mac dinh dien san bang tieng Viet trong
//   constructor, lay tu cac phim/cong thuc te cua du an) => sua chu ngay trong Details, khong can bien dich.
//
//   Phim F1 (mac dinh, doi duoc trong Details) mo lai huong dan; OpenTutorial() goi duoc tu Blueprint
//   (vi du nut trong wd_help).
// ========================================================================================

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "Tutorial.generated.h"

class APlayerController;
class SBox;
class SScrollBox;
class SWidget;
class UInputComponent;

/** Mot buoc huong dan: tieu de + noi dung (xuong dong bang \n). */
USTRUCT(BlueprintType)
struct FTutorialStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
		FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial", meta = (MultiLine = "true"))
		FString Body;

	FTutorialStep() {}
	FTutorialStep(const FString& InTitle, const FString& InBody) : Title(InTitle), Body(InBody) {}
};

/** bWasSkipped = true neu nguoi dung bam "Bo qua" (hoac phim S / Esc), false neu bam "Hoan thanh" (hoac tat tu dau). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTutorialClosedSignature, bool, bWasSkipped);

UCLASS()
class DRONETWIN_API ATutorialManager : public AActor
{
	GENERATED_BODY()

public:
	ATutorialManager();

	// ----------------------------------------------------------------------------------
	// Cau hinh
	// ----------------------------------------------------------------------------------

	/** Tu hien huong dan luc Play. Bo tick khi dang phat trien: coi nhu da xong ngay va phat OnTutorialClosed(false). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
		bool bShowOnBeginPlay = true;

	/** Cho phep mo lai bang ReopenKey. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial")
		bool bAllowReopenKey = true;

	/** Phim mo lai huong dan (mac dinh F1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial")
		FKey ReopenKey;

	/** true: dong huong dan lan thu 2 tro di (mo lai bang F1) cung phat OnTutorialClosed. Mac dinh chi phat lan dong dau tien. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial")
		bool bBroadcastOnReopenClose = false;

	/** Cac buoc huong dan. Mac dinh: 5 buoc (xem constructor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
		TArray<FTutorialStep> Steps;

	// ----------------------------------------------------------------------------------
	// Giao dien
	// ----------------------------------------------------------------------------------

	/** Z-Order trong viewport: tren log (3), camera indicator (4), prompt (5), wd_help (10), menu Swamp (15). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style")
		int32 ZOrder = 20;

	/** Nen toi toan man hinh phia sau panel (alpha = do trong suot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style")
		FLinearColor BackdropColor = FLinearColor(0.f, 0.02f, 0.05f, 0.62f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style")
		FLinearColor PanelColor = FLinearColor(0.03f, 0.06f, 0.09f, 0.96f);

	/** Mau nhan (cyan): vach tren, so buoc, thanh tien do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style")
		FLinearColor AccentColor = FLinearColor(0.f, 0.9f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style")
		FVector2D PanelSize = FVector2D(940.f, 600.f);

	/** He so phong to chung (man hinh 4K co the dat 1.5 - 2.0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style", meta = (ClampMin = "0.5", ClampMax = "4"))
		float UIScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style", meta = (ClampMin = "8"))
		int32 TitleFontSize = 26;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial|Style", meta = (ClampMin = "8"))
		int32 BodyFontSize = 17;

	// ----------------------------------------------------------------------------------
	// Su kien + truy van cho Level Blueprint
	// ----------------------------------------------------------------------------------

	/** Phat khi huong dan dong lan dau (Hoan thanh / Bo qua), hoac ngay luc Play neu bShowOnBeginPlay = false. */
	UPROPERTY(BlueprintAssignable, Category = "Tutorial")
		FTutorialClosedSignature OnTutorialClosed;

	/** true khi huong dan dang hien, hoac se hien (bShowOnBeginPlay) va chua dong lan nao. Dung duoc ca truoc khi BeginPlay chay. */
	UFUNCTION(BlueprintPure, Category = "Tutorial")
		bool IsTutorialActive() const;

	/** true khi huong dan da Hoan thanh/Bo qua, hoac bShowOnBeginPlay = false. Dung de chan wd_help. */
	UFUNCTION(BlueprintPure, Category = "Tutorial")
		bool IsTutorialCompletedOrSkipped() const;

	/** Lan dong gan nhat la "Bo qua"? */
	UFUNCTION(BlueprintPure, Category = "Tutorial")
		bool WasSkipped() const { return bLastClosedSkipped; }

	/** Mo (hoac mo lai) huong dan tu buoc 1. */
	UFUNCTION(BlueprintCallable, Category = "Tutorial")
		void OpenTutorial();

	/** Dong huong dan. bSkipped: true = "Bo qua", false = "Hoan thanh". */
	UFUNCTION(BlueprintCallable, Category = "Tutorial")
		void CloseTutorial(bool bSkipped);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	APlayerController* GetLocalPC() const;
	void BindReopenKey();
	void HandleReopenKey();
	bool TryOpenNow();
	void GoNext();
	void GoBack();
	void GoToStep(int32 NewIndex);
	void ApplyUiInputMode(APlayerController* PC);
	void RestoreGameInputMode();
	void FillDefaultSteps();

	TSharedRef<SWidget> BuildRoot();
	TSharedRef<SWidget> BuildPanel();

	bool bOpen = false;
	bool bPendingOpen = false;       // da yeu cau mo nhung chua co PlayerController / viewport
	bool bPendingReopenKey = false;
	bool bPendingClose = false;       // dong o Tick ke tiep (khong huy widget ngay trong luc xu ly click cua chinh no)
	bool bPendingCloseSkipped = false;
	bool bFinished = false;          // da dong it nhat 1 lan
	bool bLastClosedSkipped = false;
	bool bPrevShowCursor = false;
	bool bIgnoreInputApplied = false;
	int32 StepIndex = 0;

	TSharedPtr<SWidget> RootWidget;
	TSharedPtr<SScrollBox> BodyScroll;

	UPROPERTY(Transient)
		UInputComponent* KeyInputComponent = nullptr;

	UPROPERTY(Transient)
		APlayerController* BoundController = nullptr;
};
