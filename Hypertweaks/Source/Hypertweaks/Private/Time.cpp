// The time of day and the weather: the /time and /weather commands, what they do on the server, and their window.
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Command/CommandSender.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "FGHUD.h"
#include "FGInputLibrary.h"
#include "FGPlayerController.h"
#include "FGSkySphere.h"
#include "FGTimeSubsystem.h"
#include "Hypertweaks.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "TimerManager.h"
#include "UI/FGGameUI.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

constexpr float LastMinute = 1439.f / 60.f; // 23:59, in hours

void AHypertweaksSubsystem::SetTime(float Hours)
{
    AFGTimeOfDaySubsystem *Time = AFGTimeOfDaySubsystem::Get(GetWorld());
    if (!HasAuthority() || !Time || !FMath::IsFinite(Hours)) // Hours comes from a client
        return;
    Time->SetDaySeconds(FMath::Clamp(Hours, 0.f, LastMinute) * 3600.f);
    Time->ForceReplicateTimeToClients();
    Time->ForceNetUpdate();
}

void AHypertweaksSubsystem::LockTime(bool bLock)
{
    AFGTimeOfDaySubsystem *Time = AFGTimeOfDaySubsystem::Get(GetWorld());
    if (!HasAuthority() || !Time)
        return;
    bTimeLocked = bLock;
    // Speed 0, not the game's mUpdateTime: without that the clock no longer updates the sky either, so a new time wouldn't show.
    Time->SetTimeSpeedMultiplier(bLock ? 0.f : 1.f);
    Time->ForceReplicateTimeToClients();
    Time->ForceNetUpdate();
    ForceNetUpdate();
}

bool AHypertweaksSubsystem::TimeCommand(const FString &Text)
{
    if (Text == TEXT("lock") || Text == TEXT("unlock"))
    {
        LockTime(Text == TEXT("lock"));
        return true;
    }
    FString Hour = Text, Minute = TEXT("0");
    Text.Split(TEXT(":"), &Hour, &Minute);
    const auto Number = [](const FString &Digits, int32 Most) {
        for (const TCHAR Char : Digits)
            if (Char < '0' || Char > '9')
                return -1;
        const int32 Value = Digits.IsEmpty() || Digits.Len() > 2 ? -1 : FCString::Atoi(*Digits);
        return Value <= Most ? Value : -1;
    };
    const int32 Hours = Number(Hour, 23), Minutes = Number(Minute, 59);
    if (Hours < 0 || Minutes < 0)
        return false;
    SetTime(Hours + Minutes / 60.f);
    return true;
}

void AHypertweaksSubsystem::SetWeather(EHypertweaksWeather NewWeather)
{
    static const TCHAR *Names[] = {nullptr, TEXT("Clear"), TEXT("Overcast"), TEXT("Rain_Medium"), TEXT("Thunderstorm")}; // in EHypertweaksWeather order
    TActorIterator<AFGSkySphere> Sky(GetWorld());
    if (!HasAuthority() || !Sky || int32(NewWeather) >= UE_ARRAY_COUNT(Names)) // NewWeather comes from a client
        return;
    if (NewWeather == EHypertweaksWeather::Auto)
    {
        if (Sky->bLockWeatherState)
            Sky->mTimeUntilNextWeatherState = 0.f; // the game picks its next weather now
        Sky->bLockWeatherState = false;
    }
    else
    {
        const TCHAR *Name = Names[int32(NewWeather)];
        UClass *Class = LoadClass<AFGWeatherReaction>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/World/Environment/Weather/BP_Weather_%s.BP_Weather_%s_C"), Name, Name));
        if (!Class)
            return;
        Sky->bLockWeatherState = true;
        if (!IsValid(Sky->CurrentWeatherReaction) || Sky->CurrentWeatherReaction->GetClass() != Class)
            Sky->ForceSetWeather(Class);
    }
    Weather = NewWeather;
    ForceNetUpdate();
}

bool AHypertweaksSubsystem::WeatherCommand(const FString &Text)
{
    const int64 Value = StaticEnum<EHypertweaksWeather>()->GetValueByNameString(Text); // any case
    if (Value < 0 || Value > int64(EHypertweaksWeather::Storm))
        return false;
    SetWeather(EHypertweaksWeather(Value));
    return true;
}

AHypertweaksWeatherCommand::AHypertweaksWeatherCommand()
{
    CommandName = TEXT("weather");
    Usage = NSLOCTEXT("Hypertweaks", "WeatherUsage", "/weather - Open the time and weather window. Or: /weather clear, overcast, rain, storm or auto");
}

AHypertweaksTimeCommand::AHypertweaksTimeCommand()
{
    CommandName = TEXT("time");
    bOnlyUsableByPlayer = true;
    Usage = NSLOCTEXT("Hypertweaks", "TimeUsage", "/time - Open the time of day window. Or: /time 12:00, /time lock, /time unlock");
}

EExecutionStatus AHypertweaksTimeCommand::ExecuteCommand_Implementation(UCommandSender *Sender, const TArray<FString> &Arguments, const FString &)
{
    AFGPlayerController *Player = Sender->GetPlayer();
    auto *Remote = Player ? Player->GetRemoteCallObjectOfClass<UHypertweaksRemoteCallObject>() : nullptr;
    TActorIterator<AHypertweaksSubsystem> Subsystem(GetWorld());
    if (!Remote || !Subsystem)
        return EExecutionStatus::UNCOMPLETED;
    if (Arguments.IsEmpty())
        Remote->Client_OpenTime(*Subsystem);
    else if (!Run(*Subsystem, Arguments[0]))
    {
        PrintCommandUsage(Sender);
        return EExecutionStatus::BAD_ARGUMENTS;
    }
    return EExecutionStatus::COMPLETED;
}

void UHypertweaksRemoteCallObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHypertweaksRemoteCallObject, mForceNetField_UHypertweaksRemoteCallObject);
}

void UHypertweaksRemoteCallObject::Client_OpenTime_Implementation(AHypertweaksSubsystem *Subsystem)
{
    // Not yet: in single player the chat box is still sending the command, and gives input back to the game after that.
    FTimerHandle Timer;
    if (Subsystem)
        Subsystem->GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(Subsystem, [Subsystem, Player = TWeakObjectPtr<AFGPlayerController>(GetOuterAFGPlayerController())] {
            if (auto *HUD = Player.IsValid() ? Cast<AFGHUD>(Player->GetHUD()) : nullptr)
                HUD->OpenInteractUI(UHypertweaksTimeWindow::StaticClass(), Subsystem);
        }), 0.1f, false);
}

void UHypertweaksRemoteCallObject::Server_SetTime_Implementation(AHypertweaksSubsystem *Subsystem, float Hours)
{
    if (Subsystem)
        Subsystem->SetTime(Hours);
}

void UHypertweaksRemoteCallObject::Server_LockTime_Implementation(AHypertweaksSubsystem *Subsystem, bool bLock)
{
    if (Subsystem)
        Subsystem->LockTime(bLock);
}

void UHypertweaksRemoteCallObject::Server_SetWeather_Implementation(AHypertweaksSubsystem *Subsystem, EHypertweaksWeather Weather)
{
    if (Subsystem)
        Subsystem->SetWeather(Weather);
}

// --- The window. Colours, font and buttons as in the other Hyper mods. ---

namespace
{
FLinearColor Hex(const TCHAR *Value) { return FLinearColor(FColor::FromHex(Value)); }
const FLinearColor TextPrimary = Hex(TEXT("E8E8E8")), TextMuted = Hex(TEXT("ADADAD")), Orange = Hex(TEXT("E8963C"));
const FLinearColor TitleGrey = Hex(TEXT("3E3E3E")), Panel = Hex(TEXT("202021")), Well = Hex(TEXT("141414"));
const FLinearColor ButtonGrey = Hex(TEXT("414141")), ButtonOrange = Hex(TEXT("8F5015"));

TSharedRef<STextBlock> Line(const TAttribute<FText> &Value, float Size, const FLinearColor &Color = TextPrimary)
{
    // The game's composite font, so its language fallbacks resolve.
    static TStrongObjectPtr<UFont> Family(LoadObject<UFont>(nullptr, TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText")));
    return SNew(STextBlock).Text(Value).ColorAndOpacity(Color).Font(Family.IsValid() ? FSlateFontInfo(Family.Get(), Size, TEXT("Regular")) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size));
}
TSharedRef<SWidget> Surface(const TSharedRef<SWidget> &Body, const FLinearColor &Color, const FMargin &Padding)
{
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"))).BorderBackgroundColor(Color).Padding(Padding)[Body];
}
/** A white edge around what Tab chose; not after a click. The game never draws the focus. */
int32 PaintFocus(const SWidget &Of, const FGeometry &Geometry, FSlateWindowElementList &Out, int32 Layer)
{
    if (Of.HasAnyUserFocus().Get(EFocusCause::Cleared) != EFocusCause::Navigation)
        return Layer;
    static const FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, 0.f, FLinearColor::White, 2.f);
    FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(), &Ring, ESlateDrawEffect::None, FLinearColor::Transparent);
    return Layer;
}
/** A button for the keyboard too: the game leaves Enter and Space out of its menus. */
class SHypertweaksButton : public SButton
{
  public:
    virtual FReply OnKeyDown(const FGeometry &Geometry, const FKeyEvent &Key) override
    {
        if (Key.GetKey() != EKeys::Enter && Key.GetKey() != EKeys::SpaceBar)
            return SButton::OnKeyDown(Geometry, Key);
        return Key.IsRepeat() ? FReply::Handled() : ExecuteOnClick();
    }
    virtual int32 OnPaint(const FPaintArgs &Args, const FGeometry &Geometry, const FSlateRect &Culling, FSlateWindowElementList &Out, int32 Layer, const FWidgetStyle &Parent, bool bParentEnabled) const override
    {
        return PaintFocus(*this, Geometry, Out, SButton::OnPaint(Args, Geometry, Culling, Out, Layer, Parent, bParentEnabled));
    }
};
class SHypertweaksSlider : public SSlider
{
  public:
    virtual int32 OnPaint(const FPaintArgs &Args, const FGeometry &Geometry, const FSlateRect &Culling, FSlateWindowElementList &Out, int32 Layer, const FWidgetStyle &Parent, bool bParentEnabled) const override
    {
        return PaintFocus(*this, Geometry, Out, SSlider::OnPaint(Args, Geometry, Culling, Out, Layer, Parent, bParentEnabled));
    }
};
const FButtonStyle &ButtonStyle()
{
    // Shades of the button's own colour, its ButtonColorAndOpacity.
    static const FButtonStyle Style = FButtonStyle()
                                          .SetNormal(FSlateColorBrush(FLinearColor::White))
                                          .SetHovered(FSlateColorBrush(FLinearColor(1.5f, 1.5f, 1.5f)))
                                          .SetPressed(FSlateColorBrush(FLinearColor(2.2f, 2.2f, 2.2f)))
                                          .SetNormalPadding(FMargin(10, 5))
                                          .SetPressedPadding(FMargin(10, 5));
    return Style;
}
const FSliderStyle &SliderStyle()
{
    static const FSliderStyle Style = [] {
        FSlateColorBrush Thumb(Orange);
        Thumb.ImageSize = FVector2D(14, 30);
        const FSlateColorBrush Bar(Well);
        return FSliderStyle().SetNormalBarImage(Bar).SetHoveredBarImage(Bar).SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb).SetBarThickness(10);
    }();
    return Style;
}
TSharedRef<SWidget> Action(const TAttribute<FText> &Label, TFunction<void()> Callback, TFunction<bool()> Active = nullptr)
{
    return SNew(SBox).HeightOverride(42)[SNew(SHypertweaksButton)
                                             .ButtonStyle(&ButtonStyle())
                                             .ButtonColorAndOpacity_Lambda([Active] { return FSlateColor(Active && Active() ? ButtonOrange : ButtonGrey); })
                                             .HAlign(HAlign_Center)
                                             .VAlign(VAlign_Center)
                                             .OnClicked_Lambda([Callback] {
                                                 Callback();
                                                 return FReply::Handled();
                                             })[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Line(Label, 13, FLinearColor::White)]]];
}
FText UseKey(APlayerController *Player)
{
    const FText Key = Player ? UFGInputLibrary::GetInputActionNameAsText(Player, FName(TEXT("PlayerActions_Use"))) : FText();
    return Key.IsEmpty() ? FText::FromString(TEXT("E")) : Key;
}
} // namespace

UHypertweaksTimeWindow::UHypertweaksTimeWindow(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
    mSupportsCaching = false;
    mSupportsStacking = false;
    SetIsFocusable(true);
    mUseKeyboard = true;
    mUseMouse = true;
    mCaptureInput = true;
    mDisablePlayerActions = true;
    mDisableBuildGunActions = true;
    mDisablePlayerEquipmentManagement = true;
    mFlushMouseKeysOnOpen = true;
    mDesiredHorizontalAlignment = HAlign_Fill;
    mDesiredVerticalAlignment = VAlign_Fill;
    mDesiredAlignmentSize = FSlateChildSize(ESlateSizeRule::Fill);
}

UHypertweaksRemoteCallObject *UHypertweaksTimeWindow::Remote() const
{
    auto *Player = Cast<AFGPlayerController>(GetOwningPlayer());
    return Player ? Player->GetRemoteCallObjectOfClass<UHypertweaksRemoteCallObject>() : nullptr;
}

float UHypertweaksTimeWindow::Hours() const
{
    const AFGTimeOfDaySubsystem *Time = AFGTimeOfDaySubsystem::Get(GetWorld());
    return bUnsent || FPlatformTime::Seconds() - PickedAt < 0.5 || !Time ? Picked : Time->GetTimeOfDayHours();
}

void UHypertweaksTimeWindow::Pick(float NewHours)
{
    Picked = NewHours;
    PickedAt = FPlatformTime::Seconds();
    bUnsent = true;
}

TSharedRef<SWidget> UHypertweaksTimeWindow::RebuildWidget()
{
    const auto Presets = SNew(SHorizontalBox);
    // Dawn and dusk are where the game's own day and night begin.
    for (const auto &[Name, At] : {TPair<FText, float>(NSLOCTEXT("Hypertweaks", "TimeDawn", "Dawn"), 7.5f), TPair<FText, float>(NSLOCTEXT("Hypertweaks", "TimeNoon", "Noon"), 12.f),
                                   TPair<FText, float>(NSLOCTEXT("Hypertweaks", "TimeDusk", "Dusk"), 16.5f), TPair<FText, float>(NSLOCTEXT("Hypertweaks", "TimeMidnight", "Midnight"), 0.f)})
        Presets->AddSlot().FillWidth(1).Padding(3, 0)[Action(Name, [this, At] { Pick(At); })];
    const auto Weathers = SNew(SHorizontalBox);
    for (const auto &[Name, Kind] : {TPair<FText, EHypertweaksWeather>(NSLOCTEXT("Hypertweaks", "WeatherAuto", "Automatic"), EHypertweaksWeather::Auto),
                                     TPair<FText, EHypertweaksWeather>(NSLOCTEXT("Hypertweaks", "WeatherClear", "Clear"), EHypertweaksWeather::Clear),
                                     TPair<FText, EHypertweaksWeather>(NSLOCTEXT("Hypertweaks", "WeatherOvercast", "Overcast"), EHypertweaksWeather::Overcast),
                                     TPair<FText, EHypertweaksWeather>(NSLOCTEXT("Hypertweaks", "WeatherRain", "Rain"), EHypertweaksWeather::Rain),
                                     TPair<FText, EHypertweaksWeather>(NSLOCTEXT("Hypertweaks", "WeatherStorm", "Storm"), EHypertweaksWeather::Storm)})
        Weathers->AddSlot().FillWidth(1).Padding(3, 0)[Action(
            Name,
            [this, Kind] {
                if (auto *To = Remote())
                    To->Server_SetWeather(Subsystem(), Kind);
            },
            [this, Kind] { return Subsystem() && Subsystem()->HeldWeather() == Kind; })];
    const auto IsLocked = [this] { return Subsystem() && Subsystem()->IsTimeLocked(); };
    const auto Title = Surface(SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(16, 0)[Line(NSLOCTEXT("Hypertweaks", "WindowTitle", "Time and weather"), 16)] +
                                   SHorizontalBox::Slot().AutoWidth()[SNew(SBox).ToolTipText(NSLOCTEXT("Hypertweaks", "TimeClose", "Close")).WidthOverride(54)[Action(FText::FromString(TEXT("×")), [this] { Close(); })]],
                               TitleGrey, FMargin(0));
    const auto Body = Surface(
        SNew(SVerticalBox) +
            SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Line(TAttribute<FText>::CreateLambda([this] {
                                                                             const int32 Minutes = FMath::FloorToInt32(Hours() * 60.f + 0.01f) % 1440;
                                                                             return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60));
                                                                         }), 34)] +
            SVerticalBox::Slot().AutoHeight().Padding(3, 10, 3, 14)[SNew(SBox).HeightOverride(30)[SNew(SHypertweaksSlider)
                                                                                                      .Style(&SliderStyle())
                                                                                                      .MinValue(0.f)
                                                                                                      .MaxValue(LastMinute)
                                                                                                      .StepSize(0.25f)
                                                                                                      .RequiresControllerLock(false) // Left and Right move it
                                                                                                      .Value_Lambda([this] { return Hours(); })
                                                                                                      .OnValueChanged_Lambda([this](float Value) { Pick(Value); })]] +
            SVerticalBox::Slot().AutoHeight()[Presets] +
            SVerticalBox::Slot().AutoHeight().Padding(3, 10, 3, 12)[Action(
                TAttribute<FText>::CreateLambda([IsLocked] {
                    return IsLocked() ? NSLOCTEXT("Hypertweaks", "TimeUnlock", "Time is locked. Click to unlock") : NSLOCTEXT("Hypertweaks", "TimeLock", "Lock the time");
                }),
                [this, IsLocked] {
                    if (auto *To = Remote())
                        To->Server_LockTime(Subsystem(), !IsLocked());
                },
                IsLocked)] +
            SVerticalBox::Slot().AutoHeight().Padding(3, 6, 3, 6)[Line(NSLOCTEXT("Hypertweaks", "WeatherLabel", "Weather, held until you pick Automatic"), 13)] +
            SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[Weathers] +
            SVerticalBox::Slot().AutoHeight().Padding(3, 0)[Line(FText::Format(NSLOCTEXT("Hypertweaks", "TimeKeys", "{0} or Esc closes this window"), UseKey(GetOwningPlayer())), 11, TextMuted)],
        Panel, FMargin(14));
    // Shrunk to fit a small screen or a large interface scale. No dark backdrop: you see the sky change behind it.
    SAssignNew(ContentRoot, SBox).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
             [SNew(SBox).WidthOverride(560)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Title] + SVerticalBox::Slot().AutoHeight()[Body]]]];
    return ContentRoot.ToSharedRef();
}

void UHypertweaksTimeWindow::NativeConstruct()
{
    Super::NativeConstruct();
    SetAllNavigationRules(EUINavigationRule::Wrap, NAME_None); // Tab stays in the window
    SetKeyboardFocus();
}

// A dragged slider picks a new time every frame: sends the latest ten times a second at most.
void UHypertweaksTimeWindow::NativeTick(const FGeometry &Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const double Now = FPlatformTime::Seconds();
    if (!bUnsent || Now - SentAt < 0.1)
        return;
    if (auto *To = Remote())
        To->Server_SetTime(Subsystem(), Picked);
    PickedAt = SentAt = Now;
    bUnsent = false;
}

// As the other Hyper mods close their windows: PopWidget is the teardown the game itself uses.
FReply UHypertweaksTimeWindow::Close()
{
    if (bClosing)
        return FReply::Handled();
    bClosing = true;
    if (auto *Player = GetOwningPlayer())
        if (auto *HUD = Cast<AFGHUD>(Player->GetHUD()))
            if (auto *GameUI = HUD->GetGameUI())
                GameUI->PopWidget(this);
    SetVisibility(ESlateVisibility::Collapsed);
    if (ContentRoot)
        ContentRoot->SetContent(SNullWidget::NullWidget);
    RemoveFromParent();
    return FReply::Handled();
}

FReply UHypertweaksTimeWindow::NativeOnPreviewKeyDown(const FGeometry &Geometry, const FKeyEvent &Key)
{
    const FKey Pressed = Key.GetKey();
    if (Pressed == EKeys::Escape || (!Key.IsRepeat() && UFGInputLibrary::GetAbbreviatedKeyName(Pressed).EqualTo(UseKey(GetOwningPlayer()))))
        return Close();
    if (Pressed == EKeys::Tab) // the game leaves it out of its menus too
        return FReply::Handled().SetNavigation(Key.IsShiftDown() ? EUINavigation::Previous : EUINavigation::Next, ENavigationGenesis::Keyboard);
    if (Pressed == EKeys::Left || Pressed == EKeys::Right)
        return FReply::Handled().SetNavigation(Pressed == EKeys::Left ? EUINavigation::Left : EUINavigation::Right, ENavigationGenesis::Keyboard);
    return Super::NativeOnPreviewKeyDown(Geometry, Key);
}

void UHypertweaksTimeWindow::ReleaseSlateResources(bool ReleaseChildren)
{
    Super::ReleaseSlateResources(ReleaseChildren);
    ContentRoot.Reset();
}
