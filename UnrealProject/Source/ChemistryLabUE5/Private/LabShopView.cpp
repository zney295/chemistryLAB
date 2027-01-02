#include "LabMenuOverlay.h"
#include "LabSimSubsystem.h"
#include "LabChemistCharacter.h"
#include "LabUiComponents.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "LabLocalizationSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"

using namespace LabShell;

void SLabMenuOverlay::ShowShop(bool bEquipment)
{
    ShowCategory(bEquipment ? 1 : 0);
}

void SLabMenuOverlay::ShowCategory(int32 Group,int32 Index)
{
    ShopGroup=Group;
    Product=Index;
    Navigate(ELabPage::Shop);
}

void SLabMenuOverlay::ReadProducts()
{
    Products.Reset();
    const auto& Supplies=Sim->Supplies();
    for (int32 I=0;I<Supplies.Num();++I)
    {
        const auto& Supply=Supplies[I];
        auto& Row=Products.AddDefaulted_GetRef();
        Row.Key=Supply.Chemical;
        Row.Index=I;
        Row.Name=Loc->Text(TEXT("Supply.")+Row.Key);
        Row.Price=Supply.Price;
        Row.Pack=Supply.Quantity;
        Row.Unit=Supply.Unit;
        Row.Formula=Supply.Label;
        Row.Stock=Sim->Available(Row.Key);
        Row.Owned=Row.Stock>0;
        if (Sim->IsNatural(Row.Key))
        {
            Row.Group=5;
            Row.Info=Loc->Text(TEXT("Use.")+Row.Key)+TEXT("\n")+Tr(TEXT("TrayHelp"));
        }
        else Row.Info=Loc->Text(TEXT("Use.")+Row.Key);
        if (Row.Key==TEXT("ammonia") || Row.Key==TEXT("sodium-hydroxide"))
            Row.Info+=TEXT("\nGHS05   ")+Tr(TEXT("Corrosive"));
    }
    const FString Uses[]={TEXT("0.001 g    ·    ")+Tr(TEXT("Tare"))+TEXT("\n")+Tr(TEXT("FineMass")),
        TEXT("30–80 °C    ·    ")+Tr(TEXT("Heat"))+TEXT("   /   ")+Tr(TEXT("Stir")),
        TEXT("A     R   /   G   /   B    ·    ")+Tr(TEXT("Inspect")),
        TEXT("5\u00A0mL    ·    ")+Tr(TEXT("Source"))+TEXT("   →   ")+Tr(TEXT("Receiver")),
        TEXT("40×    ·    ")+Tr(TEXT("MicroscopePlot")),Tr(TEXT("Lesson10")),Tr(TEXT("GrindHint"))};
    static_assert(UE_ARRAY_COUNT(Uses)==int32(ELabEquipment::Mortar)+1);
    for (int32 I=0;I<UE_ARRAY_COUNT(Uses);++I)
    {
        const auto Device=ELabEquipment(I);
        auto& Row=Products.AddDefaulted_GetRef();
        Row.Group=1;
        Row.Index=I;
        Row.Key=Sim->EquipmentLabel(Device);
        Row.Name=Loc->Text(Row.Key);
        Row.Price=Sim->EquipmentPrice(Device);
        Row.Owned=Sim->HasEquipment(Device);
        Row.Info=Uses[I];
        if (Device==ELabEquipment::Colorimeter)
        {
            Row.Name+=TEXT("   ·   UV–Vis");
            Row.Info+=TEXT("\n[")+Chemist->Binding(TEXT("Uncap")).GetDisplayName().ToString()+
                TEXT("]   ")+Tr(TEXT("QuickScan"))+TEXT("   ·   380–750 nm");
        }
    }
    const TCHAR* Gear[]={TEXT("Coat"),TEXT("Gloves"),TEXT("Goggles"),TEXT("Boots"),TEXT("Respirator")};
    for (int32 I=0;I<UE_ARRAY_COUNT(Gear);++I)
    {
        auto& Row=Products.AddDefaulted_GetRef();
        Row.Group=2;
        Row.Index=I;
        Row.Key=Gear[I];
        Row.Name=Loc->Text(Row.Key);
        Row.Price=I==4 ? Sim->MaskPrice : 10;
        Row.Owned=I==4 ? Sim->Profile.bRespirator : !!(Sim->Profile.ProtectiveKit & (1<<I));
        Row.Equipped=!!(Sim->Worn & (1<<I));
        Row.Info=Tr(TEXT("RequiredGear"))+TEXT("   ·   ")+Tr(Row.Equipped ? TEXT("Equipped") :
            Row.Owned ? TEXT("Owned") : TEXT("MissingGear"));
    }
    for (int32 I=0;I<2;++I)
    {
        auto& Item=Products.AddDefaulted_GetRef();
        Item.Group=6;
        Item.Index=I;
        Item.Key=I ? TEXT("permanent") : TEXT("ticket");
        Item.Name=Tr(I ? TEXT("BuyPermanent") : TEXT("Ticket30"));
        Item.Price=I ? Sim->PermanentPrice : Sim->TicketPrice;
        Item.Stock=I ? 0 : Sim->Profile.SpecialTickets;
        Item.Owned=Sim->HasPermanentAccess() || Item.Stock>0;
        Item.Info=Tr(TEXT("SpecialInfo"))+TEXT("\n")+AccessText();
    }
}

int32 SLabMenuOverlay::ProductCount(int32 Group) const
{
    int32 Count=0;
    for (const auto& Row : Products)
        if (Group==3 || Group==Row.Group || (Group==4 && Row.Owned)) ++Count;
    return Count;
}

TPair<FString,FLinearColor> SLabMenuOverlay::ProductStatus(const FProduct& Item) const
{
    if (Item.Equipped) return {Tr(TEXT("Equipped")),FMath::Lerp(AccentSecondary,TextFormula,.25f)};
    if (Item.Owned) return {Tr(TEXT("Owned")),StatusSafe};
    if (Sim->Mode==ELabMode::ChaosSandbox || Sim->Profile.Health<=0 || Item.Stock+Item.Pack>10000)
        return {Tr(TEXT("Locked")),TextSecondary};
    if (Item.Price>Sim->Profile.Credits) return {Tr(TEXT("NoFunds")),StatusWarn};
    return {Tr(TEXT("Buyable")),AccentPrimary};
}

void SLabMenuOverlay::InspectProduct(int32 Id)
{
    if (CurrentPage!=ELabPage::Shop || Results.IsEmpty()) return;
    if (Results.Num()==1 && Id!=0) return;
    PressSound();
    Product=((Id%Results.Num())+Results.Num())%Results.Num();
    bInspectingProduct=true;
    Packs=1;
    Receipt.Reset();
    bDebtPrompt=false;
    ShowDetail();
    FocusCard(Product);
    if (auto Action=PrimaryAction.Pin()) FSlateApplication::Get().SetKeyboardFocus(Action);
}

#if WITH_EDITOR
bool SLabMenuOverlay::TestClickCard(int32 Id)
{
    if (!Cards.IsValidIndex(Id)) return false;
    auto Card=Cards[Id].Pin();
    if (!Card) return false;
    Card->SimulateClick();
    return OpenProduct()==Id;
}

bool SLabMenuOverlay::TestTaskRow(const FString& Id,bool Execute)
{
    const auto SelectedJob=ExpandedJob.Pin();
    auto Target=(Execute ? TaskActions : TaskToggles).FindRef(Id).Pin();
    if (!SelectedJob || !Target || (Execute && *SelectedJob!=Id)) return false;
    const bool Opening=*SelectedJob!=Id;
    Target->SimulateClick();
    return Execute || (Opening ? *SelectedJob==Id : SelectedJob->IsEmpty());
}

bool SLabMenuOverlay::TestClickPurchase()
{
    auto ButtonWidget=PurchaseButton.Pin();
    if (!ButtonWidget || !ButtonWidget->IsEnabled()) return false;
    ButtonWidget->SimulateClick();
    return true;
}
#endif

void SLabMenuOverlay::FocusCard(int32 Id)
{
    if (!CatalogScroll || !Cards.IsValidIndex(Id)) return;
    if (auto Card=Cards[Id].Pin())
    {
        if (Product!=Id)
        {
            Product=Id;
            Packs=1;
            Receipt.Reset();
            ShowDetail();
        }
        FSlateApplication::Get().SetKeyboardFocus(Card,EFocusCause::Navigation);
        CatalogScroll->ScrollDescendantIntoView(Card,false,EDescendantScrollDestination::IntoView,8.f);
    }
}

void SLabMenuOverlay::ShopCategories(TSharedRef<SVerticalBox> Rail)
{
    const TCHAR* Groups[]={TEXT("Reagents"),TEXT("Equipment"),TEXT("Protection"),TEXT("All"),TEXT("Owned"),TEXT("Minerals"),TEXT("AccessShop")};
    const TCHAR* Glyphs[]={TEXT("beaker"),TEXT("microscope"),TEXT("shield_check"),TEXT("package"),TEXT("check"),TEXT("flask_conical"),TEXT("award")};
    for (int32 I : {3,0,1,2,5,6,4})
    {
        Rail->AddSlot().AutoHeight().Padding(0,3)
        [Button(Tr(Groups[I]),[this,I]{
            ShopGroup=I;
            Product=0;
            Packs=1;
            Receipt.Reset();
            bInspectingProduct=bDebtPrompt=false;
            Refresh();
        },ShopGroup==I,Glyphs[I],ProductCount(I))];
    }
}

void SLabMenuOverlay::ShopGrid()
{
    ReadProducts();
    Columns=3;
    auto Rail=SNew(SVerticalBox);
    auto Header=SNew(SHorizontalBox);
    auto Toolbar=SNew(SHorizontalBox);
    ChildSlot
    [
        SNew(SOverlay)
        +SOverlay::Slot()[Backdrop(Scrim)]
        +SOverlay::Slot().Padding(32,22).VAlign(VAlign_Center).HAlign(HAlign_Center)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [SNew(SBox).WidthOverride(bCompact ? 1232 : 1580).HeightOverride(bCompact ? 684 : 904)
                [SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()
                    [GlassPanel(SurfaceBase,FMargin(14,10,20,10),Header)]
                    +SVerticalBox::Slot().FillHeight(1).Padding(0,14,0,0)
                    [SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,14,0)
                        [SNew(SBox).WidthOverride(268)[GlassPanel(SurfaceSidebar,FMargin(10,12),Rail)]]
                        +SHorizontalBox::Slot().FillWidth(1)
                        [GlassPanel(SurfaceBase,FMargin(12,12,12,8),
                            SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight().Padding(4,0,4,10)[Toolbar]
                            +SVerticalBox::Slot().FillHeight(1)
                            [SAssignNew(CatalogScroll,SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7))
                                +SScrollBox::Slot()[SAssignNew(GridBody,SBox)]])]]]]]
        +SOverlay::Slot()
            [SNew(SOverlay)
                .Visibility_Lambda([this]{return bInspectingProduct ? EVisibility::Visible : EVisibility::Collapsed;})
                +SOverlay::Slot()[Backdrop(Void.CopyWithNewOpacity(.42f))]
                +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(48,36)
                [SAssignNew(Drawer,SBox).WidthOverride(bCompact ? 760 : 900).MaxDesiredHeight(bCompact ? 560 : 650)
                    [SNew(SBorder).BorderImage(&ModalTile).BorderBackgroundColor(SurfaceModal).Padding(26,22)
                        [SAssignNew(DetailScroll,SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7))
                            +SScrollBox::Slot().Padding(0,0,4,0)[SAssignNew(ShopDetail,SVerticalBox)]]]]]
    ];
    Header->AddSlot().AutoWidth()[Button(Tr(TEXT("Back")),[this]{ Back(); },false,TEXT("arrow_left"))];
    Header->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,0,0)[Keycap(TEXT("Esc"))];
    Header->AddSlot().FillWidth(1).Padding(18,0).VAlign(VAlign_Center)[LabText(Tr(TEXT("Shop")),23,TextPrimary,true)];
    Header->AddSlot().AutoWidth().VAlign(VAlign_Center)
        [SNew(SBorder).BorderImage(&GoldTile).BorderBackgroundColor(SurfaceElevated).Padding(14,6)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("coins"),18,GoldGlow)]
                +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0).VAlign(VAlign_Center)[LabText(FString::FromInt(Sim->Profile.Credits),16,GoldGlow,true,false)]]];
    ShopCategories(Rail);
    if (Sim->Mode==ELabMode::ChaosSandbox)
        Rail->AddSlot().AutoHeight().Padding(12,16)[LabText(Tr(TEXT("PreviewOnly")),12,TextSecondary)];
    else if (Sim->Profile.Outstanding>0)
        Rail->AddSlot().AutoHeight().Padding(12,16)[LabText(Tr(TEXT("Outstanding"))+TEXT("  ")+FString::FromInt(Sim->Profile.Outstanding),12,StatusWarn)];
    if (!bLobby)
        Rail->AddSlot().FillHeight(1).VAlign(VAlign_Bottom)[Button(Tr(TEXT("Resume")),[this]{ Enter(); },false,TEXT("play"))];
    Toolbar->AddSlot().FillWidth(1)[SearchField(Tr(TEXT("Search")),ShopQuery,[this](FString Value){
        ShopQuery=MoveTemp(Value);
        UpdateGrid(true);
    })];
    const FString Sorts[]={Tr(TEXT("CatalogOrder")),Tr(TEXT("ByName")),Tr(TEXT("Price"))+TEXT(" ↑"),Tr(TEXT("Price"))+TEXT(" ↓")};
    Toolbar->AddSlot().AutoWidth()[Button(Sorts[SortOrder],[this]{ SortOrder=(SortOrder+1)%4; Product=0; Refresh(); },false,TEXT("sliders_horizontal"))];
    Toolbar->AddSlot().AutoWidth().Padding(5,0)[Button(Tr(TEXT("Affordable")),[this]{ bAffordable=!bAffordable; Product=0; Refresh(); },bAffordable)];
    Toolbar->AddSlot().AutoWidth()[Button(Tr(TEXT("NotOwned")),[this]{ bNotOwned=!bNotOwned; Product=0; Refresh(); },bNotOwned)];
    UpdateGrid(false);
    if (CatalogOffset>0) CatalogScroll->SetScrollOffset(CatalogOffset);
    else FocusCard(Product);
    CatalogOffset=0;
}

void SLabMenuOverlay::UpdateGrid(bool Reset)
{
    if (Reset)
    {
        Product=0;
        CatalogScroll->SetScrollOffset(0);
        Receipt.Reset();
    }
    bDebtPrompt=bInspectingProduct=false;
    Packs=1;
    Cards.Reset();
    Results.Reset();
    const auto Query=SearchKey(ShopQuery);
    for (int32 I=0;I<Products.Num();++I)
    {
        const auto& Row=Products[I];
        if (ShopGroup!=3 && ShopGroup!=Row.Group && !(ShopGroup==4 && Row.Owned)) continue;
        if ((bAffordable && Row.Price>Sim->Profile.Credits) || (bNotOwned && Row.Owned)) continue;
        if (!Query.IsEmpty() && !SearchKey(Row.Name).Contains(Query) && !SearchKey(Row.Key).Contains(Query)
            && !SearchKey(Row.Formula).Contains(Query)) continue;
        Results.Add(I);
    }
    if (SortOrder)
        Results.StableSort([this](int32 L,int32 R){
            if (SortOrder==1) return Products[L].Name<Products[R].Name;
            return SortOrder==2 ? Products[L].Price<Products[R].Price : Products[L].Price>Products[R].Price;
        });
    Product=FMath::Clamp(Product,0,FMath::Max(0,Results.Num()-1));
    if (Results.IsEmpty())
    {
        GridBody->SetContent(EmptyState(Tr(TEXT("NoResults"))));
        ShowDetail();
        return;
    }
    static const FSlateRoundedBoxBrush Head(FLinearColor::White,FVector4(8,8,0,0));
    static const FSlateRoundedBoxBrush Foot(FLinearColor::White,FVector4(0,0,8,8));
    GridBody->SetContent(SAssignNew(Catalog,SUniformGridPanel).SlotPadding(FMargin(6)));
    for (int32 Id=0;Id<Results.Num();++Id)
    {
        const auto& Item=Products[Results[Id]];
        const auto State=ProductStatus(Item);
        const auto Image=TEXT("Product_")+Item.Key.Replace(TEXT("-"),TEXT("_"));
        const auto Small=bCompact ? 130.f : 178.f;
        const bool Locked=State.Key==Tr(TEXT("Locked"));
        const FString Banner=Item.Owned ? FString(TEXT("✓   "))+State.Key : (Locked ? State.Key :
            FString::FromInt(Item.Price)+TEXT("   ")+Tr(TEXT("Credits")));
        const FLinearColor Fill=Item.Owned ? OwnedBanner : (Locked ? SurfaceHover : PriceBanner);
        const FLinearColor BannerInk=Item.Owned ? OwnedInk : (Locked ? TextSecondary : InkDark);
        auto Cell=SNew(SLabProductCard).ButtonStyle(ActionStyle(false)).ContentPadding(0)
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill).Cursor(EMouseCursor::Hand)
            .OnClicked_Lambda([this,Id]{ InspectProduct(Id); return FReply::Handled(); });
        Cell->SetMotionSource(Sim);
        Cell->SetContent(SNew(SBorder).BorderImage(&Tile).Padding(2)
            .BorderBackgroundColor_Lambda([this,Id]{return Id==Product ? BorderFocus : BorderSubtle.CopyWithNewOpacity(.65f);})
            [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor_Lambda([this,Id]{
                const auto Widget=Cards.IsValidIndex(Id) ? Cards[Id].Pin() : nullptr;
                return Widget && Widget->IsHovered() ? SurfaceHover : SurfaceElevated;
            }).Padding(0)
                [SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()
                    [SNew(SBorder).BorderImage(&Head).BorderBackgroundColor(SurfaceCardHead).Padding(13,9)
                        [SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)
                                [LabText(Item.Name,14,TextPrimary,true,false)]]
                            +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0).VAlign(VAlign_Center)
                            [LabText(Item.Group==0 || Item.Group==5 ? Item.Formula : FString(),12,AccentCyan,true,false)]]]
                    +SVerticalBox::Slot().AutoHeight().Padding(9,10).HAlign(HAlign_Center)[Art(Image,Small)]
                    +SVerticalBox::Slot().AutoHeight().Padding(13,0,13,8)
                    [SNew(SBox).HeightOverride(20)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                        .HAlign(HAlign_Left)[LabText(Item.Group==0 || Item.Group==5 ?
                            FString::Printf(TEXT("+%g\u00A0%s"),Item.Pack,*Item.Unit) :
                            Tr(Item.Group==6 ? TEXT("AccessShop") : Item.Group==2 ? TEXT("Protection") : TEXT("Equipment")),12,TextSecondary,false,false)]]]
                    +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(40)
                        [SNew(SBorder).BorderImage(&Foot).BorderBackgroundColor(Fill).Padding(9,5)
                            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                                .HAlign(HAlign_Center)[LabText(Banner,13,BannerInk,true,false)]]]]]]);
        Cards.Add(Cell);
        Catalog->AddSlot(Id%Columns,Id/Columns)[Cell];
    }
    // UniformGrid sizes to the highest occupied column. Keep a single search
    // result at card width without introducing a focusable placeholder.
    if (Results.Num()<Columns) Catalog->AddSlot(Columns-1,0)[SNew(SBox)];
    ShowDetail();
}

void SLabMenuOverlay::ShowDetail()
{
    ShopDetail->ClearChildren();
    DetailScroll->SetScrollOffset(0);
    PrimaryAction.Reset();
#if WITH_EDITOR
    PurchaseButton.Reset();
#endif
    auto RightCol=SNew(SVerticalBox);
    auto Add=[RightCol](TSharedRef<SWidget> Widget,float Gap=10.f){
        RightCol->AddSlot().AutoHeight().Padding(0,0,0,Gap)[Widget];
    };
    if (Sim->bSaveFailed) Add(LabText(Tr(TEXT("SaveError")),13,StatusDanger,true));
    if (!Receipt.IsEmpty()) Add(LabText(Receipt,12,StatusSafe,true));
    if (!Results.IsValidIndex(Product)) return;
    const auto& Item=Products[Results[Product]];
    const bool Preview=Sim->Mode==ELabMode::ChaosSandbox;
    const auto State=ProductStatus(Item);
    const bool Unique=Item.Owned && (Item.Group==1 || Item.Group==2 ||
        (Item.Group==6 && Sim->HasPermanentAccess()));
    const bool Wearable=Item.Group==2 && Unique;
    const int32 Cost=Unique ? 0 : Packs*Item.Price;
    const int32 Balance=Sim->Profile.Credits-Cost;
    auto Step=[this](int32 Delta){
        Packs=FMath::Clamp(Packs+Delta,1,99);
        Receipt.Reset();
        ShowDetail();
    };
    auto PreviousItem=Button(TEXT("←"),[this]{ InspectProduct(Product-1); });
    auto NextItem=Button(TEXT("→"),[this]{ InspectProduct(Product+1); });
    if (Results.Num()==1)
    {
        PreviousItem->SetVisibility(EVisibility::Collapsed);
        NextItem->SetVisibility(EVisibility::Collapsed);
    }
    ShopDetail->AddSlot().AutoHeight().Padding(0,0,0,14)
    [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LabText(FString::Printf(TEXT("%02d  /  %02d"),Product+1,Results.Num()),12,TextSecondary,true)]
        +SHorizontalBox::Slot().AutoWidth()[PreviousItem]
        +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)[NextItem]
        +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0)[Button(TEXT("×"),[this]{ Back(); })]];
    ShopDetail->AddSlot().AutoHeight()
    [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,26,0)
        [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceCardHead).Padding(24)
            [Art(TEXT("Product_")+Item.Key.Replace(TEXT("-"),TEXT("_")),bCompact ? 200 : 280)]]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[RightCol]];
    Add(LabText(Item.Name,22,TextPrimary,true),6);
    if (Item.Group==0 || Item.Group==5)
    {
        FString Pack=FString::Printf(TEXT("%s   ·   +%.0f\u00A0%s"),*Item.Formula,Item.Pack,*Item.Unit);
        if (Item.Key==TEXT("organic-kit")) Pack+=TEXT(" + 5 g");
        if (Item.Stock>=0) Pack+=FString::Printf(TEXT("   ·   %s %.2f\u00A0%s"),*Tr(TEXT("Stock")),Item.Stock,*Item.Unit);
        if (Item.Stock>=0 && Item.Key==TEXT("organic-kit"))
            Pack+=FString::Printf(TEXT(" + %.3g g"),Sim->Available(TEXT("phenol")));
        Add(LabText(Pack,13,AccentCyan,true));
    }
    auto Description=LabText(Item.Info,13,TextSecondary,false,false);
    // Keep the last glyph clear of the scroller at fractional DPI.
    Description->SetWrapTextAt(bCompact ? 408.f : 468.f);
    Add(Description);
    if (Item.Group==6 && Item.Owned)
        Add(PrimaryButton(Tr(TEXT("SpecialLab")),[this]{ Navigate(ELabPage::Special); }));
    if (Item.Group==5 && Item.Owned)
        Add(Button(Tr(TEXT("SupplyCabinet")),[this]{ CabinetType=4; Navigate(ELabPage::Cabinet); }));
    if (Item.Key.EndsWith(TEXT("-kit")))
        Add(Button(Tr(TEXT("SupplyCabinet")),[this]{ Navigate(ELabPage::Cabinet); },false,TEXT("beaker")));
    if (Item.Group==1)
    {
        static constexpr int32 Lessons[]={5,6,17,7,8,10,9};
        Add(Button(Tr(TEXT("Tutorial")),[this,Index=Item.Index]{
            bProductGuide=true;
            ShowLesson(Lessons[Index]);
        },false,TEXT("graduation_cap")));
    }
    if (Preview)
    {
        Add(LabText(Unique ? State.Key : Tr(TEXT("PreviewOnly")),12,TextSecondary));
        Add(PrimaryButton(Tr(TEXT("Career")),[this]{ Navigate(ELabPage::Career); },TEXT("briefcase_business")));
        return;
    }
    if ((Item.Group==1 || Item.Group==6) && Unique)
    {
        Add(SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(OwnedBanner).Padding(14,8)
            [LabText(TEXT("✓   ")+State.Key,13,OwnedInk,true,false)]);
        return;
    }
    if (Item.Group==0 || Item.Group==5)
    {
        auto Minus=Button(TEXT("−"),[Step]{ Step(-1); });
        auto Plus=Button(TEXT("+"),[Step]{ Step(1); });
        Minus->SetEnabled(Packs>1);
        Plus->SetEnabled(Packs<99 && Item.Stock+(Packs+1)*Item.Pack<=10000);
        Add(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Minus]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Center)
                [LabText(FString::Printf(TEXT("%d   ·   %.0f\u00A0%s"),Packs,Packs*Item.Pack,*Item.Unit),14,AccentCyan,true,false)]
            +SHorizontalBox::Slot().AutoWidth()[Plus]);
    }
    if (!Receipt.IsEmpty() && (bAffordable || bNotOwned || ShopGroup==4)) return;
    const bool Debt=Item.Group==2 && Balance<0;
    if (!Unique)
    {
        Add(SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceInput).Padding(14,10)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LabText(Tr(TEXT("Total")),13,TextSecondary)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[LabText(FString::FromInt(Cost)+TEXT("  ")+Tr(TEXT("Credits")),16,GoldGlow,true,false)]],6);
        Add(LabText(Tr(TEXT("Remaining"))+TEXT("   ")+FString::FromInt(FMath::Max(0,Balance)),12,TextSecondary));
    }
    if (Balance<0 && !Debt)
        Add(LabText(Tr(TEXT("NoFunds"))+TEXT("    ·    −")+FString::FromInt(-Balance)+TEXT("  ")+Tr(TEXT("Credits")),13,StatusWarn,true));
    if (bDebtPrompt && Debt)
    {
        Add(Confirm(Tr(TEXT("Outstanding"))+TEXT("   +")+FString::FromInt(-Balance),
            Button(Tr(TEXT("Cancel")),[this]{ bDebtPrompt=false; ShowDetail(); }),
            PrimaryButton(Tr(TEXT("Buy")),[this]{ Checkout(); })));
        return;
    }
    const bool Enabled=Sim->Profile.Health>0 && (Balance>=0 || (Debt && Sim->Profile.Outstanding-Balance<=1000000))
        && Item.Stock+Packs*Item.Pack<=10000 && !(Item.Group==6 && Item.Stock>=999);
    const auto Caption=Wearable ? Tr(Item.Equipped ? TEXT("RemoveGear") : TEXT("Wear")) :
        !Enabled ? (Balance<0 ? Tr(TEXT("NoFunds")) : Tr(TEXT("Locked"))) : Debt ? Tr(TEXT("Outstanding"))+TEXT(" +")+FString::FromInt(-Balance) : Tr(TEXT("Buy"));
    const auto ActionInk=Enabled ? FLinearColor::White : TextSecondary;
    auto Action=SNew(SLabRailButton).ButtonStyle(Enabled ? PrimaryStyle() : ActionStyle(false)).HAlign(HAlign_Center)
        .ContentPadding(FMargin(18,12)).Cursor(EMouseCursor::Hand)
        .OnClicked_Lambda([this,Debt]{
            if (Chemist.IsValid() && Sim.IsValid())
            {
                PressSound();
                if (Debt) { bDebtPrompt=true; ShowDetail(); }
                else Checkout();
            }
            return FReply::Handled();
        })
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Icon(Wearable ? TEXT("shield_check") : TEXT("shopping_bag"),18,ActionInk)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LabText(Caption,14,ActionInk,true)]];
    if (Enabled) Action->UseLightFocusRing();
    Action->SetMotionSource(Sim);
    Action->SetEnabled(Enabled);
    Add(Action);
    if (Enabled) PrimaryAction=Action;
#if WITH_EDITOR
    PurchaseButton=StaticCastSharedRef<SButton>(Action);
#endif
}

void SLabMenuOverlay::Checkout()
{
    if (!Results.IsValidIndex(Product)) return;
    const auto Item=Products[Results[Product]];
    const double Now=FPlatformTime::Seconds();
    if (Item.Key==LastPurchaseKey && Now-LastCheckout<.45) return;
    LastPurchaseKey=Item.Key;
    LastCheckout=Now;
    const bool Ok=Item.Group==6 ? Sim->BuyAccess(Item.Index==1) :
        (Item.Group==0 || Item.Group==5) ? Sim->BuySupply(Item.Key,Packs) :
        Item.Group==1 ? Sim->BuyEquipment(ELabEquipment(Item.Index)) : Sim->ChangeGear(Item.Index);
    Sim->UiSound(Ok ? (Item.Owned && Item.Group==2 ? ELabUiSound::Toggle : ELabUiSound::Purchase) : ELabUiSound::Error);
    Receipt.Reset();
    if (Ok)
        Receipt=Tr(Item.Group==2 && Item.Owned ? (Item.Equipped ? TEXT("Owned") : TEXT("Equipped")) : TEXT("Purchased"))+TEXT("   ·   ")+Item.Name;
    CatalogOffset=CatalogScroll->GetScrollOffset();
    if (bAffordable || bNotOwned || ShopGroup==4)
    {
        // A disappearing selection must not arm the next buy button under the cursor.
        bInspectingProduct=false;
        Refresh();
        return;
    }
    Refresh();
    bInspectingProduct=true;
    ShowDetail();
}
