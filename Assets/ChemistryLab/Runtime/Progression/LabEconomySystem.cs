using System;
using System.Collections.Generic;

namespace ChemistryLab.Desktop
{
    public enum LabUpgrade { Storage, RecoveryI, RecoveryII, RecoveryIII, HoodShield, SupplyDiscount, RarePackages }

    public readonly struct LabUpgradeOffer
    {
        public readonly LabUpgrade Upgrade;
        public readonly int Rank, Price;
        private readonly string vi, en;

        public LabUpgradeOffer(LabUpgrade upgrade, int rank, int price, string vi, string en)
        { Upgrade = upgrade; Rank = rank; Price = price; this.vi = vi; this.en = en; }
        public string Name => LabLocalization.Text(vi, en);
    }

    public sealed class LabEconomySystem
    {
        public const int SparePrice = 120;
        public const int RecoveryCredits = 150;
        public const int RetainedReceipts = 50;
        public static readonly IReadOnlyList<LabUpgradeOffer> Upgrades = Array.AsReadOnly(new[]
        {
            new LabUpgradeOffer(LabUpgrade.Storage, 2, 260, "Kho mở rộng · +16 lô", "Expanded storage · +16 batches"),
            new LabUpgradeOffer(LabUpgrade.RecoveryI, 2, 200, "Thu hồi I · +2%", "Recovery I · +2%"),
            new LabUpgradeOffer(LabUpgrade.RecoveryII, 4, 420, "Thu hồi II · +4%", "Recovery II · +4%"),
            new LabUpgradeOffer(LabUpgrade.RecoveryIII, 6, 660, "Thu hồi III · +6%", "Recovery III · +6%"),
            new LabUpgradeOffer(LabUpgrade.HoodShield, 3, 450, "Kính chắn cường lực tủ hút", "Reinforced hood sash"),
            new LabUpgradeOffer(LabUpgrade.SupplyDiscount, 4, 380, "Chiết khấu nguyên liệu · 15%", "Supply discount · 15%"),
            new LabUpgradeOffer(LabUpgrade.RarePackages, 4, 320, "Gói nguyên liệu hiếm · 250 g", "Rare supply packs · 250 g")
        });

        private readonly LabProfileStore store;
        private readonly LabSafetySystem safety;
        private readonly SynthesizedInventory inventory;
        private readonly Dictionary<string, LabStockEntry> stock = new Dictionary<string, LabStockEntry>(StringComparer.Ordinal);

        public LabEconomySystem(LabProfileStore store, LabSafetySystem safety, SynthesizedInventory inventory)
        {
            this.store = store;
            this.safety = safety;
            this.inventory = inventory;
            foreach (var entry in store.Data.Stock)
                if (entry != null && !string.IsNullOrEmpty(entry.ChemicalId) && entry.Grams >= 0d && !double.IsInfinity(entry.Grams))
                    stock[entry.ChemicalId] = entry;
            if (store.Data.SuppliesInitialized) return;
            foreach (var chemical in DesktopChemistryDatabase.AllChemicals)
                if (chemical.Id != "water") AddStock(chemical.Id, CostPerGram(chemical) > 1.3d ? 180d : 350d);
            store.Data.SuppliesInitialized = true;
        }

        public int Rank => (int)Math.Floor((1d + Math.Sqrt(1d + .08d * store.Data.Experience)) * .5d);
        public int Capacity => Owns(LabUpgrade.Storage) ? 44 : 28;
        public float RecoveryBonus => Owns(LabUpgrade.RecoveryIII) ? .06f
            : Owns(LabUpgrade.RecoveryII) ? .04f : Owns(LabUpgrade.RecoveryI) ? .02f : 0f;
        public int Spares => store.Data.SpareVessels;
        public IReadOnlyList<LabTradeReceipt> Receipts => store.Data.Receipts;
        public bool Owns(LabUpgrade upgrade) => (store.Data.Upgrades & (1 << (int)upgrade)) != 0;

        public double StockFor(string id) => id == "water" ? double.PositiveInfinity
            : id != null && stock.TryGetValue(id, out var entry) ? entry.Grams : 0d;

        public bool TryWithdraw(string id, double grams)
        {
            if (!(grams > 0d) || double.IsInfinity(grams) || StockFor(id) + .000001d < grams) return false;
            if (id != "water") stock[id].Grams = Math.Max(0d, stock[id].Grams - grams);
            return true;
        }

        private void AddStock(string id, double grams)
        {
            if (id == "water") return;
            if (!stock.TryGetValue(id, out var entry))
            {
                entry = new LabStockEntry { ChemicalId = id };
                stock.Add(id, entry);
                store.Data.Stock.Add(entry);
            }
            entry.Grams += grams;
        }

        public int BuyPrice(string id, int grams)
        {
            if (grams != 25 && grams != 100 && grams != 250) return -1;
            var chemical = RuntimeChemicalRegistry.GetChemical(id);
            if (chemical == null) return -1;
            if (chemical.Id == "water") return 0;
            var curated = DesktopChemistryDatabase.GetChemical(id) != null;
            if (!curated && !store.Data.Discoveries.Exists(item => item.ChemicalId == id)) return -1;
            var unit = CostPerGram(chemical) * (curated ? 1d : 1.45d);
            if (grams == 250 && unit > 1.3d && !Owns(LabUpgrade.RarePackages)) return -1;
            return (int)Math.Ceiling(unit * grams * (grams == 25 ? 1d : grams == 100 ? .91d : .84d)
                * (Owns(LabUpgrade.SupplyDiscount) ? .85d : 1d));
        }

        public bool Buy(string id, int grams)
        {
            var price = BuyPrice(id, grams);
            if (!safety.TrySpend(price)) return false;
            AddStock(id, grams);
            FileReceipt(new LabTradeReceipt
            {
                Kind = LabTradeKind.Supply, Formula = RuntimeChemicalRegistry.GetChemical(id).Formula,
                Grams = grams, CreditChange = -price
            });
            return true;
        }

        public int SellPrice(SynthesizedBatch batch, double grams, float premium = 0f)
        {
            var value = Appraise(batch, grams, premium);
            return value <= 0d ? 0 : (int)Math.Min(int.MaxValue, Math.Floor(value + (premium == 0f ? store.Data.BrokerageRemainder : 0d)));
        }

        private static double Appraise(SynthesizedBatch batch, double grams, float premium)
        {
            if (batch == null || !(grams > 0d) || double.IsInfinity(grams) || grams > batch.AvailableGrams + .000001d)
                return 0;
            var definition = RuntimeChemicalRegistry.GetChemical(batch.ChemicalId);
            var baseValue = definition == null ? 2.2d : Math.Max(2.2d, CostPerGram(definition) * 2.8d);
            var quality = .4d + .6d * Math.Max(0f, Math.Min(1f, batch.PurityFraction));
            var rarity = (batch.Confidence == CompoundConfidence.RuleDerived ? 1.12d : 1d)
                * (1d + Math.Min(4, Math.Max(0, batch.SynthesisDepth - 1)) * .14d);
            return baseValue * grams * quality * rarity * (1d + premium);
        }

        public bool TrySell(string batchId, double grams, out int credits)
        {
            credits = 0;
            var batch = inventory.Find(batchId);
            var value = Appraise(batch, grams, 0f);
            if (value <= 0d || !inventory.TryConsume(batchId, grams, out _, exact: true, persist: false)) return false;
            var accrued = value + store.Data.BrokerageRemainder;
            credits = (int)Math.Min(int.MaxValue, Math.Floor(accrued));
            store.Data.BrokerageRemainder = accrued - Math.Floor(accrued);
            var previousBalance = safety.Credits;
            safety.Credit(credits);
            FileReceipt(new LabTradeReceipt
            {
                Kind = LabTradeKind.Brokerage, Formula = batch.Formula, BatchId = batch.BatchId,
                Grams = grams, PurityFraction = batch.PurityFraction, CreditChange = safety.Credits - previousBalance
            });
            return true;
        }

        public bool BuyUpgrade(LabUpgrade upgrade)
        {
            foreach (var offer in Upgrades)
            {
                if (offer.Upgrade != upgrade) continue;
                if (Rank < offer.Rank || Owns(upgrade) || !safety.TrySpend(offer.Price)) return false;
                store.Data.Upgrades |= 1 << (int)upgrade;
                FileReceipt(new LabTradeReceipt { Kind = LabTradeKind.Upgrade, Upgrade = upgrade, CreditChange = -offer.Price });
                return true;
            }
            return false;
        }

        public bool BuySpare()
        {
            if (Spares >= 8 || !safety.TrySpend(SparePrice)) return false;
            store.Data.SpareVessels++;
            FileReceipt(new LabTradeReceipt { Kind = LabTradeKind.SpareVessel, CreditChange = -SparePrice });
            return true;
        }

        public bool BuyRespirator()
        {
            if (!safety.BuyRespirator()) return false;
            FileReceipt(new LabTradeReceipt { Kind = LabTradeKind.Respirator, CreditChange = -LabSafetySystem.RespiratorPrice });
            return true;
        }

        private void FileReceipt(LabTradeReceipt receipt)
        {
            receipt.Serial = ++store.Data.ReceiptSerial;
            receipt.Utc = DateTime.UtcNow.ToString("O", System.Globalization.CultureInfo.InvariantCulture);
            receipt.Balance = safety.Credits;
            var receipts = store.Data.Receipts;
            receipts.Add(receipt);
            if (receipts.Count > RetainedReceipts) receipts.RemoveRange(0, receipts.Count - RetainedReceipts);
            store.Save();
        }

        public bool TryRecovery(ResearchObjective objective, out int credits)
        {
            credits = 0;
            if (objective == null) return false;
            var qualifiesForGrant = safety.Credits < 100;
            var granted = false;
            if (qualifiesForGrant) foreach (var need in objective.Inputs)
            {
                var shortage = need.Grams - StockFor(need.ChemicalId);
                if (!(shortage > .001d)) continue;
                AddStock(need.ChemicalId, shortage);
                granted = true;
            }
            if (objective.RequiresPpe && !safety.RespiratorOwned && safety.Credits < LabSafetySystem.RespiratorPrice)
            {
                store.Data.Grants.Add("ppe-loan");
                store.Data.RespiratorOwned = true;
                store.Data.RespiratorEquipped = true;
                granted = true;
            }
            if (!granted) return false;
            if (qualifiesForGrant && !store.Data.Grants.Contains(objective.Id))
            {
                store.Data.Grants.Add(objective.Id);
                safety.Credit(RecoveryCredits);
                credits = RecoveryCredits;
            }
            store.Save();
            return true;
        }

        private static double CostPerGram(ChemicalDefinition chemical)
        {
            if (chemical.Id == "water") return .10d;
            if (chemical.Id.StartsWith("silver-", StringComparison.Ordinal)
                || chemical.Id == "potassium-permanganate" || chemical.Id == "lead-nitrate") return 2.12d;
            if (chemical.Id.EndsWith("-acid", StringComparison.Ordinal)
                || chemical.Id.StartsWith("sodium-", StringComparison.Ordinal)) return .52d;
            if (CompoundGenerationMatrix.TryFindNormalised(chemical.Formula, out var info)
                && (info.Hazards & (ChemicalHazardFlags.Oxidizer | ChemicalHazardFlags.HeavyMetal)) != 0) return 1.55d;
            if (chemical.Id.StartsWith("synth-", StringComparison.Ordinal)) return 1.04d;
            return .88d;
        }
    }
}
