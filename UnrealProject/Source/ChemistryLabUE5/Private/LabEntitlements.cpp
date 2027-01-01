#include "LabSimSubsystem.h"
#include "LabVesselActor.h"
#include "EngineUtils.h"

int32 ULabSimSubsystem::Today()
{
    return int32(FDateTime::Now().GetDate().GetTicks()/ETimespan::TicksPerDay);
}

bool ULabSimSubsystem::ClaimDay(int32 Day)
{
    if (Profile.bNeedsShower || bSpecialRoom || GuidedLesson!=INDEX_NONE || Day<=Profile.CheckinDay || Day<=0) return false;
    const auto Before=Profile;
    const int32 Next=(Day==Profile.CheckinDay+1 ? Profile.CheckinStreak%7 : 0)+1;
    Profile.CheckinDay=Day;
    Profile.CheckinStreak=Next;
    const int32 NoticeCount=Notices.Num();
    ChangeCredits(Reward(Next),TEXT("Daily"),true);
    const auto& Item=Supplies()[(Next-1)%3];
    const double Stock=Profile.Stock.Contains(Item.Chemical) ? Profile.Stock.FindRef(Item.Chemical) : Item.Quantity;
    Profile.Stock.Add(Item.Chemical,FMath::Min(10000.,Stock+Item.Quantity));
    if (Next==3 || Next==7) Profile.SpecialTickets=FMath::Min(999,Profile.SpecialTickets+1);
    if (SaveProfile()) return true;
    Notices.SetNum(NoticeCount);
    Profile=Before;
    return false;
}

bool ULabSimSubsystem::BuyAccess(bool Permanent)
{
    const int32 Cost=Permanent ? PermanentPrice : TicketPrice;
    if (Profile.bNeedsShower || bSpecialRoom || GuidedLesson!=INDEX_NONE || HasPermanentAccess() || Profile.Credits<Cost ||
        (!Permanent && Profile.SpecialTickets>=999) || FPlatformTime::Seconds()-LastOrderTime<.45) return false;
    const auto Before=Profile;
    Profile.Credits-=Cost;
    if (Permanent) Profile.bSpecialLabPermanent=true;
    else ++Profile.SpecialTickets;
    if (!SaveProfile()) { Profile=Before; return false; }
    LastOrderTime=FPlatformTime::Seconds();
    LastOrder=TEXT("@access");
    return true;
}

bool ULabSimSubsystem::IsNatural(const FString& Key)
{
    static const TSet<FString> Names={TEXT("calcite"),TEXT("quartz"),TEXT("pyrite"),TEXT("malachite"),TEXT("hematite"),TEXT("native-sulfur"),TEXT("activated-carbon"),TEXT("halite"),TEXT("baking-soda"),TEXT("vinegar"),TEXT("eggshell")};
    return Names.Contains(Key);
}

bool ULabSimSubsystem::StartSpecial()
{
    if (Profile.bNeedsShower || bSpecialRoom || GuidedLesson!=INDEX_NONE || HasPendingContract() || Profile.Health<=0) return false;
    const bool Redeem=!HasPermanentAccess() && Profile.TimedPassSecondsRemaining<=0;
    if (Redeem && Profile.SpecialTickets<1) return false;
    // Reuse the teaching sandbox's deep copy of vessels and working tools.
    if (!BeginGuidance(0)) return false;
    GuidedLesson=INDEX_NONE;
    bSpecialRoom=true;
    if (Redeem)
    {
        --Profile.SpecialTickets;
        Profile.TimedPassSecondsRemaining=1800;
        if (!SaveProfile())
        {
            ++Profile.SpecialTickets;
            Profile.TimedPassSecondsRemaining=0;
            StopSpecial();
            return false;
        }
    }
    for (TActorIterator<ALabVesselActor> It(GetWorld());It;++It) It->ResetVessel();
    bHoodOn=bDistilling=false;
    LastPassTick=PassCheckpoint=0;
    return true;
}

bool ULabSimSubsystem::ConsumePass(double Seconds)
{
    if (!bSpecialRoom || HasPermanentAccess() || Seconds<=0 || !FMath::IsFinite(Seconds)) return false;
    Profile.TimedPassSecondsRemaining=FMath::Max(0.,Profile.TimedPassSecondsRemaining-Seconds);
    PassCheckpoint+=Seconds;
    if (PassCheckpoint>=5 || Profile.TimedPassSecondsRemaining<=0)
    {
        PassCheckpoint=0;
        SaveProfile();
    }
    return Profile.TimedPassSecondsRemaining<=0;
}

void ULabSimSubsystem::StopSpecial()
{
    if (!bSpecialRoom) return;
    bSpecialRoom=false;
    GuidedLesson=0;
    EndGuidance(false);
    LastPassTick=0;
}
