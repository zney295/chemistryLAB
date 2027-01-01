using System;
using System.Collections.Generic;
using System.IO;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    [Serializable]
    public sealed class LabProfile
    {
        public int SchemaVersion = 1;
        public int Credits = LabSafetySystem.StartingCredits;
        public long Experience;
        public float Health = 100f;
        public bool RespiratorOwned, RespiratorEquipped, GasTrapConnected;
        public bool FanOn = true;
        public int IncidentCount;
        public float TotalExposure;
        public double BrokerageRemainder;
        public int Upgrades, BuiltModules, SpareVessels, BrokenStations, CampaignIndex;
        public long ContractSerial;
        public long ReceiptSerial;
        public int OrganicLabTokens;
        public long OrganicLabLastFreeUtcTicks;
        public string PinnedContract;
        public bool InventoryMigrated, SuppliesInitialized;
        public List<LabStockEntry> Stock = new List<LabStockEntry>();
        public List<SynthesizedBatch> Batches = new List<SynthesizedBatch>();
        public List<SynthesizedBatch> Discoveries = new List<SynthesizedBatch>();
        public List<LabContractOffer> Offers = new List<LabContractOffer>();
        public List<string> Observed = new List<string>();
        public List<LabReactionRecord> ObservedReactions = new List<LabReactionRecord>();
        public List<string> Grants = new List<string>();
        public List<LabIncidentRecord> Incidents = new List<LabIncidentRecord>();
        public List<LabTradeReceipt> Receipts = new List<LabTradeReceipt>();
    }

    public enum LabTradeKind { Supply, Brokerage, SpareVessel, Respirator, Upgrade, BuildModule }

    [Serializable]
    public sealed class LabTradeReceipt
    {
        public long Serial;
        public string Utc, Formula, BatchId;
        public LabTradeKind Kind;
        public LabUpgrade Upgrade;
        public LabModuleId BuiltModule;
        public double Grams;
        public float PurityFraction;
        public int CreditChange, Balance;

        public string Number => Serial.ToString("D6", System.Globalization.CultureInfo.InvariantCulture);

        public string ItemName
        {
            get
            {
                switch (Kind)
                {
                    case LabTradeKind.SpareVessel:
                        return LabLocalization.Text("Bình dự phòng", "Spare vessel");
                    case LabTradeKind.Respirator:
                        return LabLocalization.Text("Mặt nạ lọc độc", "Respirator");
                    case LabTradeKind.Upgrade:
                        foreach (var offer in LabEconomySystem.Upgrades)
                            if (offer.Upgrade == Upgrade) return offer.Name;
                        return LabLocalization.Text("Nâng cấp thiết bị", "Equipment upgrade");
                    case LabTradeKind.BuildModule:
                        foreach (var offer in LabEconomySystem.Modules)
                            if (offer.Id == BuiltModule) return offer.Name;
                        return LabLocalization.Text("Module phòng thí nghiệm", "Lab module");
                    default:
                        return Formula;
                }
            }
        }
    }

    [Serializable]
    public sealed class LabReactionRecord
    {
        public string Id, Product, Equation, FirstUtc;
        public bool Derived, Redox;
    }

    [Serializable]
    public sealed class LabStockEntry
    {
        public string ChemicalId;
        public double Grams;
    }

    [Serializable]
    public sealed class LabIncidentRecord
    {
        public string Utc, Formula;
        public LabStation Station;
        public CatastropheTrigger Catastrophe;
        public float HealthLost;
        public int CreditsLost;
        public bool Evacuated, Protected;
    }

    /// <summary>One atomic document for inventory, credits, discoveries and fulfilment.</summary>
    public sealed class LabProfileStore
    {
        private readonly string path;
        private bool loadedBackup;
        public LabProfile Data { get; }
        public bool SavePending { get; private set; }

        public LabProfileStore(string path = null)
        {
            this.path = path;
            var primary = Read(path);
            var backup = primary == null && path != null ? Read(path + ".bak") : null;
            loadedBackup = backup != null;
            Data = primary ?? backup ?? new LabProfile();
            Data.Credits = Math.Max(0, Data.Credits);
            Data.OrganicLabTokens = Math.Max(0, Data.OrganicLabTokens);
            var nowTicks = DateTime.UtcNow.Ticks;
            if (Data.OrganicLabLastFreeUtcTicks < 0L || Data.OrganicLabLastFreeUtcTicks > nowTicks)
                Data.OrganicLabLastFreeUtcTicks = 0L;
            Data.Experience = Math.Max(0L, Data.Experience);
            Data.Health = float.IsNaN(Data.Health) || float.IsInfinity(Data.Health)
                ? 100f
                : Mathf.Clamp(Data.Health, 0f, 100f);
            Data.CampaignIndex = Math.Max(0, Data.CampaignIndex);
            Data.SpareVessels = Math.Max(0, Math.Min(10, Data.SpareVessels));
            Data.BrokenStations &= 0x3;
            Data.ContractSerial = Math.Max(0L, Data.ContractSerial);
            Data.ReceiptSerial = Math.Max(0L, Data.ReceiptSerial);
            if (!(Data.BrokerageRemainder >= 0d && Data.BrokerageRemainder < 1d)) Data.BrokerageRemainder = 0d;

            Data.Stock ??= new List<LabStockEntry>();
            Data.Stock.RemoveAll(entry => entry == null || string.IsNullOrEmpty(entry.ChemicalId)
                || entry.Grams < 0d || double.IsNaN(entry.Grams) || double.IsInfinity(entry.Grams));
            var seenStock = new HashSet<string>(StringComparer.Ordinal);
            for (var i = Data.Stock.Count - 1; i >= 0; i--)
                if (!seenStock.Add(Data.Stock[i].ChemicalId)) Data.Stock.RemoveAt(i);

            Data.Batches ??= new List<SynthesizedBatch>();
            Data.Batches.RemoveAll(batch => batch == null || string.IsNullOrEmpty(batch.BatchId));
            var seenBatches = new HashSet<string>(StringComparer.Ordinal);
            for (var i = Data.Batches.Count - 1; i >= 0; i--)
                if (!seenBatches.Add(Data.Batches[i].BatchId)) Data.Batches.RemoveAt(i);

            Data.Discoveries ??= new List<SynthesizedBatch>();
            Data.Discoveries.RemoveAll(entry => entry == null || string.IsNullOrEmpty(entry.ChemicalId));
            Data.Offers ??= new List<LabContractOffer>();
            Data.Offers.RemoveAll(offer => offer == null || string.IsNullOrEmpty(offer.Id));
            Data.Observed ??= new List<string>();
            Data.Observed.RemoveAll(string.IsNullOrEmpty);
            Data.ObservedReactions ??= new List<LabReactionRecord>();
            Data.ObservedReactions.RemoveAll(record => record == null || string.IsNullOrEmpty(record.Id));
            Data.Grants ??= new List<string>();
            Data.Grants.RemoveAll(string.IsNullOrEmpty);
            Data.Incidents ??= new List<LabIncidentRecord>();
            Data.Incidents.RemoveAll(record => record == null);
            Data.Receipts ??= new List<LabTradeReceipt>();
            Data.Receipts.RemoveAll(receipt => receipt == null);
        }

        public bool Save()
        {
            if (path == null) return true;
            var temporary = path + ".tmp";
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path)));
                using (var file = new FileStream(temporary, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    using (var writer = new StreamWriter(file, new System.Text.UTF8Encoding(false), 4096, true))
                        writer.Write(JsonUtility.ToJson(Data, true));
                    file.Flush(true);
                }
                // Boot saves immediately after recovery. Never rotate the corrupt
                // primary over the only known good copy on that first write.
                if (File.Exists(path)) File.Replace(temporary, path, loadedBackup ? null : path + ".bak");
                else File.Move(temporary, path);
                loadedBackup = false;
                SavePending = false;
                return true;
            }
            catch (Exception error) when (error is IOException || error is UnauthorizedAccessException)
            {
                if (!SavePending) Debug.LogWarning("Could not save lab-progression.json: " + error.Message);
                SavePending = true;
                return false;
            }
        }

        private static LabProfile Read(string path)
        {
            if (path == null || !File.Exists(path)) return null;
            try
            {
                var profile = JsonUtility.FromJson<LabProfile>(File.ReadAllText(path));
                return profile != null && profile.SchemaVersion == 1 ? profile : null;
            }
            catch (Exception error) when (error is IOException || error is UnauthorizedAccessException || error is ArgumentException)
            {
                Debug.LogWarning("Could not read lab progression: " + error.Message);
                return null;
            }
        }
    }
}
