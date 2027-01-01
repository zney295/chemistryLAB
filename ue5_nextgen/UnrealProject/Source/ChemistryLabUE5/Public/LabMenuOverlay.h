#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

enum class ELabPage : uint8 { Career, Video, Audio, Controls, Journal, Shop, Achievements, Desk, Microscope, Tutorial, Access, Cabinet, Home, General, Modes, Daily, Special, Loading, DemoEnd };

class SLabMenuOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SLabMenuOverlay) {}
        SLATE_ARGUMENT(class ALabChemistCharacter*, User)
    SLATE_END_ARGS()
    void ShowPage(ELabPage Page);
    void ClosePreview();
    void ShowLesson(int32 Id) { Lesson=FMath::Clamp(Id,0,LessonCount-1); ShowPage(ELabPage::Tutorial); }
    void ShowContextLesson();
#if WITH_EDITOR
    bool TestSettings(bool ReadBack);
    bool TestClickCard(int32 Id);
    bool TestTaskRow(const FString& Id,bool Execute=false);
    bool TestClickPurchase();
    int32 CardCount() const { return Cards.Num(); }
    int32 ActiveLesson() const { return CurrentPage==ELabPage::Tutorial ? Lesson : INDEX_NONE; }
    int32 OpenProduct() const { return CurrentPage==ELabPage::Shop && bInspectingProduct ? Product : INDEX_NONE; }
#endif
    void ShowShop(bool bEquipment);
    void InspectProduct(int32 Id);
    void ShowProtection() { ShowCategory(2); }
    void Construct(const FArguments& Args);
    TSharedPtr<SWidget> InitialFocus();
    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
private:
    friend class ALabChemistCharacter;
    TWeakObjectPtr<class ALabChemistCharacter> Chemist;
    TWeakObjectPtr<class ULabSimSubsystem> Sim;
    TWeakObjectPtr<class ULabLocalizationSubsystem> Loc;
    TWeakObjectPtr<class ULabScalabilitySubsystem> Graphics;
    TSharedPtr<class SVerticalBox> Body;
    TWeakPtr<SWidget> PrimaryAction;
    TArray<TWeakPtr<SWidget>> HomeRows;
    TSharedPtr<class SVerticalBox> SettingsPreview;
    FName Pending;
    FString Guess, Feedback;
    ELabPage CurrentPage = ELabPage::Home;
    bool bLobby = false;
    int32 ShopGroup = 3;
    struct FProduct
    {
        FString Key,Name,Formula,Info,Unit;
        int32 Group=0,Index=0,Price=0;
        double Pack=0,Stock=0;
        bool Owned=false,Equipped=false;
    };
    TArray<FProduct> Products;
    TArray<int32> Results;
    TSharedPtr<class SVerticalBox> ShopDetail;
    TSharedPtr<class SBox> GridBody;
    TSharedPtr<class SScrollBox> DetailScroll;
    FString ShopQuery,Receipt;
    int32 SortOrder=0,Packs=1;
    bool bAffordable=false,bNotOwned=false,bDebtPrompt=false,bCompact=false;
    float CatalogOffset=0;
    void ReadProducts();
    void ShowCategory(int32 Group,int32 Index=0);
    void UpdateGrid(bool Reset);
    void ShowDetail();
    void Checkout();
    TPair<FString,FLinearColor> ProductStatus(const FProduct& Item) const;
    int32 Product = 0;
    bool bInspectingProduct = false;
    int32 ProductCount(int32 Group) const;
    void ShopCategories(TSharedRef<class SVerticalBox> Rail);
    int32 Lesson = 0;
    bool bQuickGuide = false;
    bool bProductGuide = false;
    static constexpr int32 LessonCount = 20;
    static constexpr int32 LessonsPerGroup = 5;
    TArray<ELabPage> History;
    TMap<FString,TSharedPtr<class FDeferredCleanupSlateBrush>> Artwork;
    TSharedRef<SWidget> Art(const FString& Name,float Size,FLinearColor Tint=FLinearColor::White);
    TSharedRef<SWidget> Icon(const FString& Name,float Size,FLinearColor Tint);
    void Back();
    void Navigate(ELabPage Page);
    void Tutorial();
    FString LessonTitle(int32 Id) const;
    void Home();
    void ModeSelect();
    void Special();
    void Checkin();
    void General();
    void ResetSettings();
    void DemoEnd();
    TSharedRef<SWidget> Scene(const FString& Name);
    TSharedRef<SWidget> GlassPanel(FLinearColor Tint,FMargin Insets,TSharedRef<SWidget> Content) const;
    TSharedRef<SWidget> SearchField(const FString& Hint,const FString& Query,TFunction<void(FString)> Change);
    TSharedRef<SWidget> ShellPanel(const FString& Caption,float Width,float Height);
    TSharedPtr<class SBox> Drawer;
    FString AccessText() const;
    double LastCheckout=-1;
    FString LastPurchaseKey;
    void TitleScreen();
    TWeakObjectPtr<class ALabVesselActor> DisplayFlask;
    TWeakObjectPtr<class AActor> BackgroundBottle;
    double LastSampleUpdate = 0.;
    double VideoFrameSeconds=0.;
    float PageFade=0;
    void Tick(const FGeometry& Geometry,double Now,float Dt) override;
    void Access();
    FString BindNotice;
    void Toggle(const FString& Name,bool Enabled,TFunction<void(bool)> Change);
    void Notebook();
    void NotebookRail(TSharedRef<class SVerticalBox> Rail);
    void JournalRows();
    void Observation();
    void Achievements();
    int32 ReactionFilter=0,AwardFilter=0;
    bool bFavorites=false;
    FString SelectedReaction,JournalQuery;
    TSharedPtr<class SScrollBox> JournalList;
    TSharedPtr<class SVerticalBox> ObservationPanel;
    void ShopGrid();
    TSharedPtr<class SUniformGridPanel> Catalog;
    TSharedPtr<class SScrollBox> CatalogScroll;
    TSharedPtr<class SScrollBox> PageScroll;
    TArray<TWeakPtr<class SButton>> Cards;
#if WITH_EDITOR
    TWeakPtr<class SButton> PurchaseButton;
    TWeakPtr<FString> ExpandedJob;
    TMap<FString,TWeakPtr<class SButton>> TaskToggles,TaskActions;
#endif
    int32 Columns=3;
    void FocusCard(int32 Id);
    void PressSound() const;
    void Desk();
    void SampleReport();
    void Cabinet();
    void DispatchView();
    void SubmitDispatch();
    TSharedRef<SWidget> IonPicker();
    int32 Chapter=0, AnalysisTab=0, DispatchTier=1, CabinetType=0;
    bool bDispatch=false;
    FString CabinetQuery, CabinetNotice;
    TSharedPtr<class SWrapBox> CabinetRows;
    void FillCabinet();
    void Assay();
    void Microscope();
    int32 Magnification = 40;
    void Enter();
    FString Tr(const TCHAR* Key) const;
    void Refresh();
    void Career();
    int32 CareerFilter=0;
    bool bShowResult=false,bConfirmCancel=false;
    FString ChosenJob;
    void StartJob(const FString& Id,bool Forensic,bool Distill);
    void SubmitSample();
    void SubmissionPanel();
    void CareerRail(TSharedRef<class SVerticalBox> Rail);
    void ApplyDisplay(class UGameUserSettings* Settings);
    TSharedRef<SWidget> SettingsButton(const FString& Caption,TFunction<void()> Click,bool Cycle=false);
    void Video();
    void Audio();
    void Controls();
    void Label(const FString& Value);
    void Slider(const FString& Name,float Initial,TFunction<void(float)> Change,float Min=0,float Max=100,FString Unit=TEXT("%"),int32 Channel=INDEX_NONE);
    enum class EButtonRole : uint8 { Standard, Tab, Primary, Destructive };
    TSharedRef<SWidget> Button(const FString& Caption,TFunction<void()> Click,bool Selected=false,
        const FString& Glyph=FString(),int32 Count=INDEX_NONE,EButtonRole Role=EButtonRole::Standard);
    TSharedRef<SWidget> PrimaryButton(const FString& Caption,TFunction<void()> Click,const FString& Glyph=FString());
};
