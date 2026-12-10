using System;

namespace ChemistryLab.Desktop
{
    public sealed class OrganicLabAccess
    {
        public const int TokenPriceCredits = 100;
        public static readonly TimeSpan FreeInterval = TimeSpan.FromHours(24);

        private readonly LabProfileStore store;
        public bool IsOpen { get; private set; }
        public int Tokens => store.Data.OrganicLabTokens;

        public OrganicLabAccess(LabProfileStore store) => this.store = store;

        public DateTime NextFreeUtc
        {
            get
            {
                var last = store.Data.OrganicLabLastFreeUtcTicks;
                return last <= 0 ? DateTime.SpecifyKind(DateTime.MinValue, DateTimeKind.Utc)
                    : new DateTime(Math.Min(last, DateTime.MaxValue.Ticks - FreeInterval.Ticks)
                        + FreeInterval.Ticks, DateTimeKind.Utc);
            }
        }

        public bool TryExchangeToken()
        {
            var data = store.Data;
            if (data.Credits < TokenPriceCredits || Tokens == int.MaxValue) return false;
            data.Credits -= TokenPriceCredits;
            data.OrganicLabTokens++;
            if (store.Save()) return true;
            data.Credits += TokenPriceCredits;
            data.OrganicLabTokens--;
            return false;
        }

        public bool TryOpen(bool useFreeVisit, DateTime utcNow)
        {
            if (IsOpen || (useFreeVisit ? utcNow < NextFreeUtc : Tokens <= 0)) return false;
            var data = store.Data;
            var previousTick = data.OrganicLabLastFreeUtcTicks;
            var previousTokens = Tokens;
            if (useFreeVisit) data.OrganicLabLastFreeUtcTicks = utcNow.Ticks;
            else data.OrganicLabTokens--;
            if (store.Save())
            {
                IsOpen = true;
                return true;
            }
            data.OrganicLabLastFreeUtcTicks = previousTick;
            data.OrganicLabTokens = previousTokens;
            return false;
        }
    }
}
