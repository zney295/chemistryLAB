using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    public enum LabOperationsPage { Missions, Store, Journal, Safety, OrganicLab }

    internal sealed class LabOperationsConsole
    {
        private readonly DesktopLabGame game;
        private readonly Font font;
        private readonly Font documentFont, monoFont;
        private readonly Texture2D paperStock;
        private readonly RectTransform overlay, panel, view, content, receiptPanel;
        private readonly Text title, balance, notice;
        private readonly Text receiptTitle, receiptDate, receiptType, receiptItem, receiptDetails, receiptChange, receiptBalance;
        private readonly Button olderReceipt, newerReceipt;
        private readonly Text[] headers = new Text[5];
        private readonly Image[] headerImages = new Image[5];
        private readonly InputField search;
        private readonly ScrollRect scroll;
        private readonly Button previousPage, nextPage;
        private readonly Text pageIndex;
        private const int PageSize = 20;
        private int pageNumber, matchingRows;
        private enum StoreMode { Supplies, Gear, Builder, Brokerage }
        private enum SupplyCategory { All, Acid, Base, Salt, Metal, Other }

        private int receiptOffset;
        private long lastReceiptSerial;
        private StoreMode storeMode;
        private SupplyCategory supplyCategory;
        private bool journalReactions;
        private string selectedReactionId;
        private string storeFilter = "", journalFilter = "", organicFilter = "";
        private bool organicFreeReady;
        private float nextOrganicClockCheck;
        private GameObject previousSelection;
        public bool Visible => overlay.gameObject.activeSelf;
        public bool OpenedFromLobby { get; private set; }
        public LabOperationsPage Page { get; private set; }

        public static bool EditingText
        {
            get
            {
                var selected = EventSystem.current?.currentSelectedGameObject;
                var input = selected == null ? null : selected.GetComponent<InputField>();
                return input != null && input.isFocused;
            }
        }

        public LabOperationsConsole(Transform root, DesktopLabGame game, Font font)
        {
            this.game = game;
            this.font = font;
            documentFont = LabTheme.CreateDocumentFont();
            monoFont = LabTheme.CreateMonoFont();
            paperStock = Resources.Load<Texture2D>("Art/Studio/PaperStock");
            overlay = Box(root, "Lab Operations Overlay", new Color(.026f, .031f, .035f, .78f));
            Anchor(overlay, 0f, 0f, 1f, 1f);
            panel = Box(overlay, "Lab Operations Console", new Color(.19f, .208f, .207f));
            Anchor(panel, .10f, .085f, .90f, .923f);

            title = Label(panel, "", 29, LabTheme.UiText);
            Anchor((RectTransform)title.transform, .026f, .902f, .63f, .985f);
            balance = Label(panel, "", 17, LabTheme.UiBorderGlow, TextAnchor.MiddleRight);
            Anchor((RectTransform)balance.transform, .49f, .902f, .91f, .985f);
            var close = Action(panel, "ESC  ×", game.CloseOperations);
            Anchor((RectTransform)close.transform, .925f, .916f, .986f, .975f);

            var tabs = Box(panel, "Operations tabs", new Color(.13f, .15f, .16f));
            Anchor(tabs, .023f, .827f, .977f, .899f);
            var horizontal = tabs.gameObject.AddComponent<HorizontalLayoutGroup>();
            horizontal.spacing = 5;
            horizontal.childControlWidth = true;
            horizontal.childControlHeight = true;
            horizontal.childForceExpandWidth = true;
            horizontal.childForceExpandHeight = true;
            for (var i = 0; i < headers.Length; i++)
            {
                var page = (LabOperationsPage)i;
                // Preserve OpenedFromLobby when switching tabs from a Lobby-opened console.
                var button = Action(tabs, "", () => ShowPageInternal(page));
                headers[i] = button.GetComponentInChildren<Text>();
                headerImages[i] = button.GetComponent<Image>();
            }

            search = Field(panel, "", false);
            Anchor((RectTransform)search.transform, .024f, .745f, .49f, .811f);
            search.onValueChanged.AddListener(value =>
            {
                if (Page == LabOperationsPage.Store) storeFilter = value;
                else if (Page == LabOperationsPage.Journal) journalFilter = value;
                else if (Page == LabOperationsPage.OrganicLab) organicFilter = value;
                pageNumber = 0;
                Refresh(true);
            });

            previousPage = Action(panel, "‹", () => MovePage(-1));
            Anchor((RectTransform)previousPage.transform, .778f, .745f, .821f, .811f);
            nextPage = Action(panel, "›", () => MovePage(1));
            Anchor((RectTransform)nextPage.transform, .934f, .745f, .977f, .811f);
            pageIndex = Label(panel, "", 16, LabTheme.UiTextDim, TextAnchor.MiddleCenter);
            Anchor((RectTransform)pageIndex.transform, .824f, .745f, .933f, .811f);

            view = Box(panel, "Visible operations rows", new Color(.105f, .122f, .128f));
            Anchor(view, .023f, .107f, .977f, .733f);
            view.gameObject.AddComponent<RectMask2D>();
            scroll = view.gameObject.AddComponent<ScrollRect>();
            scroll.viewport = view;
            scroll.horizontal = false;
            scroll.movementType = ScrollRect.MovementType.Clamped;
            scroll.scrollSensitivity = 62f;
            content = Rect(view, "Operations rows");
            content.anchorMin = new Vector2(0f, 1f);
            content.anchorMax = new Vector2(1f, 1f);
            content.pivot = new Vector2(.5f, 1f);
            content.sizeDelta = Vector2.zero;
            content.anchoredPosition = Vector2.zero;
            var rows = content.gameObject.AddComponent<VerticalLayoutGroup>();
            rows.padding = new RectOffset(10, 10, 10, 10);
            rows.spacing = 5f;
            rows.childControlWidth = true;
            rows.childControlHeight = true;
            rows.childForceExpandHeight = false;
            rows.childForceExpandWidth = true;
            content.gameObject.AddComponent<ContentSizeFitter>().verticalFit = ContentSizeFitter.FitMode.PreferredSize;
            scroll.content = content;

            receiptPanel = Paper(panel, "Trade receipt", torn: true);
            Anchor(receiptPanel, .713f, .209f, .977f, .808f);
            receiptTitle = Print(receiptPanel, "", 27, .095f, .858f, .905f, .953f, heading: true);
            receiptTitle.gameObject.name = "Receipt title";
            receiptDate = Print(receiptPanel, "", 16, .095f, .798f, .905f, .851f, mono: true);
            receiptDate.gameObject.name = "Receipt number and date";
            PaperRule(receiptPanel, .785f);
            receiptType = Print(receiptPanel, "", 18, .095f, .716f, .905f, .770f, mono: true);
            receiptItem = Print(receiptPanel, "", 29, .095f, .575f, .905f, .710f, heading: true);
            receiptItem.gameObject.name = "Receipt item";
            receiptDetails = Print(receiptPanel, "", 19, .095f, .371f, .905f, .561f, mono: true);
            PaperRule(receiptPanel, .344f);
            receiptChange = Print(receiptPanel, "", 27, .095f, .207f, .905f, .326f, mono: true);
            receiptChange.gameObject.name = "Receipt credit change";
            receiptBalance = Print(receiptPanel, "", 18, .095f, .116f, .905f, .205f, mono: true);
            var receiptControls = Rect(panel, "Receipt archive");
            Anchor(receiptControls, .713f, .117f, .977f, .189f);
            olderReceipt = Action(receiptControls, "", () => MoveReceipt(1));
            olderReceipt.gameObject.name = "Older receipt";
            Anchor((RectTransform)olderReceipt.transform, 0f, 0f, .48f, 1f);
            newerReceipt = Action(receiptControls, "", () => MoveReceipt(-1));
            newerReceipt.gameObject.name = "Newer receipt";
            Anchor((RectTransform)newerReceipt.transform, .52f, 0f, 1f, 1f);
            notice = Label(panel, "", 17, LabTheme.UiTextDim);
            Anchor((RectTransform)notice.transform, .026f, .022f, .97f, .096f);
            overlay.gameObject.SetActive(false);
        }

        public void OpenFromLobby(LabOperationsPage page)
        {
            OpenedFromLobby = true;
            ShowPageInternal(page);
        }

        public void SelectStoreBuilderMode()
        {
            storeMode = StoreMode.Builder;
            pageNumber = 0;
            Refresh(true);
        }

        public void Show(LabOperationsPage page)
        {
            OpenedFromLobby = false;
            ShowPageInternal(page);
        }

        public void ClearLobbyReturn() => OpenedFromLobby = false;

        private void ShowPageInternal(LabOperationsPage page)
        {
            Page = page;
            pageNumber = 0;
            if (page == LabOperationsPage.Store || page == LabOperationsPage.Journal)
                search.SetTextWithoutNotify(page == LabOperationsPage.Store ? storeFilter : journalFilter);
            else if (Page == LabOperationsPage.OrganicLab)
                search.SetTextWithoutNotify(organicFilter);
            if (page == LabOperationsPage.Store) receiptOffset = 0;
            overlay.gameObject.SetActive(true);
            overlay.SetAsLastSibling();
            notice.text = "";
            Refresh(true);
            headerImages[(int)page].GetComponent<Button>().Select();
        }

        public void Hide() => overlay.gameObject.SetActive(false);

        public bool DefocusSearch()
        {
            if (!EditingText || search == null) return false;
            if (search.isFocused && !string.IsNullOrEmpty(search.text))
            {
                search.text = "";
            }
            EventSystem.current?.SetSelectedGameObject(headerImages[(int)Page].gameObject);
            return true;
        }

        public void TickOrganicAccess()
        {
            if (!Visible) return;
            var selection = EventSystem.current?.currentSelectedGameObject;
            if (selection != previousSelection)
            {
                previousSelection = selection;
                if (selection != null && selection.transform.IsChildOf(content))
                {
                    // Keyboard navigation can select buttons outside the RectMask2D.
                    var bounds = RectTransformUtility.CalculateRelativeRectTransformBounds(view, selection.transform);
                    var delta = bounds.min.y < view.rect.yMin ? view.rect.yMin - bounds.min.y
                        : bounds.max.y > view.rect.yMax ? view.rect.yMax - bounds.max.y : 0f;
                    if (Mathf.Abs(delta) > .1f)
                    {
                        scroll.StopMovement();
                        content.anchoredPosition += Vector2.up * delta;
                    }
                }
            }
            if (Page != LabOperationsPage.OrganicLab || game.OrganicLab.IsOpen
                || Time.unscaledTime < nextOrganicClockCheck) return;
            nextOrganicClockCheck = Time.unscaledTime + 1f;
            if (organicFreeReady != (DateTime.UtcNow >= game.OrganicLab.NextFreeUtc)) Refresh(false);
        }

        public void SetNotice(string message, bool error)
        {
            // Do not destroy/rebuild rows just to show a status or error banner (preserves focus & avoids GC hitch).
            notice.color = error ? LabTheme.UiHazard : LabTheme.UiSuccess;
            notice.text = message;
        }

        public void Refresh(bool toTop)
        {
            if (!Visible) return;
            title.text = LabLocalization.Text("Điều hành phòng thí nghiệm", "Lab operations");
            balance.text = game.Progression.RankTitle + "  ·  " + game.Progression.Experience + " EXP  ·  "
                + game.SafetySystem.Credits + LabLocalization.Text(" tín dụng", " credits");
            headers[0].text = LabLocalization.Text("Nhiệm vụ & hợp đồng", "Campaign & contracts");
            headers[1].text = LabLocalization.Text("Cửa hàng & Xây dựng", "Shop & Builder");
            headers[2].text = LabLocalization.Text("Sổ tay khám phá", "Discovery journal");
            headers[3].text = LabLocalization.Text("An toàn & sự cố", "Safety & incidents");
            headers[4].text = LabLocalization.Text("Lab tự do · O", "Free Lab · O");
            for (var i = 0; i < headers.Length; i++)
                headerImages[i].color = (int)Page == i ? new Color(.52f, .39f, .20f) : new Color(.22f, .26f, .28f);
            var organic = Page == LabOperationsPage.OrganicLab;
            var store = Page == LabOperationsPage.Store;
            var storeSearchable = store && (storeMode == StoreMode.Supplies || storeMode == StoreMode.Brokerage);
            var showSearch = Page == LabOperationsPage.Journal || storeSearchable || (organic && game.OrganicLab.IsOpen);
            search.gameObject.SetActive(showSearch);
            ((Text)search.placeholder).text = organic
                ? LabLocalization.Text("Tìm theo tên, công thức hoặc nhóm", "Search by name, formula or family")
                : LabLocalization.Text("Tìm theo công thức", "Filter by formula");
            var missions = Page == LabOperationsPage.Missions;
            var expandView = missions || (store && !storeSearchable);
            Anchor(view, .023f, .107f, store ? .692f : .977f, expandView ? .805f : .733f);
            Anchor((RectTransform)search.transform, .024f, .745f, store ? .466f : .49f, .811f);
            Anchor((RectTransform)previousPage.transform, store ? .493f : .778f, .745f, store ? .542f : .821f, .811f);
            Anchor((RectTransform)pageIndex.transform, store ? .544f : .824f, .745f, store ? .64f : .933f, .811f);
            Anchor((RectTransform)nextPage.transform, store ? .643f : .934f, .745f, store ? .692f : .977f, .811f);
            receiptPanel.gameObject.SetActive(store);
            olderReceipt.transform.parent.gameObject.SetActive(store);
            if (store) RefreshReceipt();
            var priorFocusName = EventSystem.current?.currentSelectedGameObject != null
                && EventSystem.current.currentSelectedGameObject.transform.IsChildOf(content)
                ? EventSystem.current.currentSelectedGameObject.name : null;
            for (var i = content.childCount - 1; i >= 0; i--)
            {
                var row = content.GetChild(i);
                row.gameObject.SetActive(false);
                Object.Destroy(row.gameObject);
            }

            matchingRows = 0;
            switch (Page)
            {
                case LabOperationsPage.Missions: BuildMissions(); break;
                case LabOperationsPage.Store: BuildStore(); break;
                case LabOperationsPage.Journal: BuildJournal(); break;
                case LabOperationsPage.Safety: BuildSafety(); break;
                case LabOperationsPage.OrganicLab: BuildOrganicLab(); break;
            }
            var pages = Math.Max(1, (matchingRows + PageSize - 1) / PageSize);
            if (pageNumber >= pages)
            {
                pageNumber = pages - 1;
                Refresh(true);
                return;
            }
            previousPage.gameObject.SetActive(pages > 1);
            nextPage.gameObject.SetActive(pages > 1);
            pageIndex.gameObject.SetActive(pages > 1);
            previousPage.interactable = pageNumber > 0;
            nextPage.interactable = pageNumber + 1 < pages;
            pageIndex.text = (pageNumber + 1) + " / " + pages;
            if (toTop) scroll.verticalNormalizedPosition = 1f;
            if (!string.IsNullOrEmpty(priorFocusName))
            {
                var restored = FindChildByName(content, priorFocusName);
                if (restored != null && restored.TryGetComponent<Selectable>(out var action) && action.IsInteractable())
                    EventSystem.current?.SetSelectedGameObject(restored);
                else EventSystem.current?.SetSelectedGameObject(headerImages[(int)Page].gameObject);
            }
        }

        private void MovePage(int delta)
        {
            pageNumber += delta;
            Refresh(true);
        }

        private bool InPage()
        {
            var index = matchingRows++;
            return index / PageSize == pageNumber;
        }

        private void BuildMissions()
        {
            var progress = game.Progression;
            var objective = progress.Current;
            var campaign = Paper(content, "Campaign sheet");
            campaign.GetComponent<RawImage>().uvRect = new Rect(0f, .35f, 1f, .28f);
            campaign.gameObject.AddComponent<LayoutElement>().preferredHeight = objective == null ? 63f : 163f;
            if (objective == null)
                Print(campaign, LabLocalization.Text("Đã hoàn thành chiến dịch", "Campaign complete"),
                    23, .023f, .12f, .977f, .88f, heading: true);
            else
            {
                Print(campaign, LabLocalization.Text("Chương ", "Chapter ") + objective.Chapter + "/5   ·   "
                    + LabProgressionSystem.ChapterName(objective.Chapter) + "    " + progress.CampaignIndex + "/" + progress.CampaignLength,
                    18, .023f, .710f, .82f, .887f);
                PaperRule(campaign, .682f, .023f, .977f);
                Print(campaign, objective.Name + (objective.Name == objective.Formula ? "" : "  ·  " + objective.Formula),
                    27, .023f, .391f, .80f, .651f, heading: true);
                Print(campaign, ObjectiveRequirements(objective), 18, .023f, .061f, .805f, .394f);
                var pin = Action(campaign, LabLocalization.Text("Ghim chiến dịch", "Pin campaign"),
                    () => { progress.PinCampaign(); Changed(true, LabLocalization.Text("Đã ghim chiến dịch.", "Campaign pinned.")); });
                Anchor((RectTransform)pin.transform, .827f, .191f, .977f, .455f);
            }

            Row(LabLocalization.Text("Hợp đồng nghiên cứu", "Research contracts"), 41f, true);
            var folder = Rect(content, "Contract folder");
            folder.gameObject.AddComponent<LayoutElement>().preferredHeight = 267f;
            var columns = folder.gameObject.AddComponent<HorizontalLayoutGroup>();
            columns.spacing = 17f;
            columns.childControlWidth = columns.childControlHeight = true;
            columns.childForceExpandWidth = columns.childForceExpandHeight = true;
            foreach (var offer in progress.Offers)
            {
                var contract = progress.ContractObjective(offer);
                var id = offer.Id;
                var sheet = Paper(folder, "Research contract " + offer.Tier);
                sheet.GetComponent<RawImage>().uvRect = new Rect(.09f * (int)offer.Tier, .14f, .80f, .71f);
                var clip = Box(sheet, "Spring clip", new Color(.29f, .33f, .33f));
                clip.GetComponent<Image>().raycastTarget = false;
                Anchor(clip, .401f, .957f, .599f, 1f);
                var lip = Box(clip, "Brushed clip lip", new Color(.57f, .61f, .61f));
                lip.GetComponent<Image>().raycastTarget = false;
                Anchor(lip, .028f, .11f, .972f, .34f);
                Print(sheet, EndlessContractGenerator.TierName(offer.Tier)
                    + (offer.Accepted ? LabLocalization.Text("  ·  Đã nhận", "  ·  Accepted") : ""),
                    19, .064f, .799f, .924f, .937f);
                PaperRule(sheet, .785f, .064f, .936f);
                Print(sheet, contract.Formula, 37, .064f, .574f, .936f, .761f, heading: true);
                Print(sheet, ObjectiveRequirements(contract), 19, .064f, .281f, .936f, .577f);
                Print(sheet, LabLocalization.Text("Thưởng hợp đồng  +", "Contract premium  +")
                    + Math.Round(EndlessContractGenerator.Premium(offer.Tier) * 100f) + "%",
                    16, .064f, .195f, .936f, .289f).color = new Color(.17f, .27f, .21f);
                var accept = Action(sheet, offer.Accepted ? LabLocalization.Text("Ghim", "Pin") : LabLocalization.Text("Nhận", "Accept"),
                    () => Changed(progress.Accept(id), LabLocalization.Text("Đã ghim hợp đồng.", "Contract pinned.")));
                accept.gameObject.name = "Accept contract " + offer.Tier;
                Anchor((RectTransform)accept.transform, .064f, .050f, .484f, .190f);
                var refresh = Action(sheet, LabLocalization.Text("Đổi · 25", "Refresh · 25"),
                    () => Changed(progress.RefreshOffer(id), LabLocalization.Text("Đã đổi hợp đồng.", "New contract offered.")));
                refresh.gameObject.name = "Refresh contract " + offer.Tier;
                Anchor((RectTransform)refresh.transform, .515f, .050f, .936f, .190f);
            }

            if (objective != null) DeliverRows(null, objective, false);
            foreach (var offer in progress.Offers)
            {
                if (offer.Accepted) DeliverRows(offer.Id, progress.ContractObjective(offer), true);
            }
        }

        private void DeliverRows(string id, ResearchObjective objective, bool showWaiting)
        {
            if (objective.Observe || objective.RetainBatch) return;
            var eligible = false;
            foreach (var batch in game.ProductBatches)
            {
                if (!game.Progression.Qualifies(objective, batch)) continue;
                eligible = true;
                var batchId = batch.BatchId;
                var row = Row(objective.Name + "  ·  " + BatchLabel(batch), 53f);
                var action = AddAction(row, LabLocalization.Text("Nộp lô", "Deliver batch"), () =>
                {
                    var delivered = game.Progression.Deliver(id, batchId, out var paid);
                    Changed(delivered, LabLocalization.Text("Đã giao mẫu · +", "Delivered · +") + paid);
                });
                action.gameObject.name = "Deliver " + batchId;
            }
            if (!eligible && showWaiting)
                Row(objective.Formula + LabLocalization.Text(" · Đang chờ lô đạt yêu cầu.", " · Awaiting an eligible batch."), 45f);
        }

        internal static string FunctionalTags(OrganicLabChemistry.Sample sample)
        {
            string Tag(string tag) => tag switch
            {
                "ReducingSugar" => LabLocalization.Text("Đường khử", "Reducing sugar"),
                "CarboxylicAcid" => LabLocalization.Text("Axit cacboxylic", "Carboxylic acid"),
                "HydroxyAcid" => LabLocalization.Text("Axit hydroxy", "Hydroxy acid"),
                "FattyAcid" => LabLocalization.Text("Axit béo", "Fatty acid"),
                "AminoAcid" => LabLocalization.Text("Axit amin", "Amino acid"),
                "Alcohol" => LabLocalization.Text("Ancol", "Alcohol"),
                "Alkene" => LabLocalization.Text("Anken", "Alkene"),
                "Solvent" => LabLocalization.Text("Dung môi", "Solvent"),
                "Ester" => LabLocalization.Text("Este", "Ester"),
                "Aldehyde" => LabLocalization.Text("Anđehit", "Aldehyde"),
                "Ether" => LabLocalization.Text("Ete", "Ether"),
                "Disaccharide" => LabLocalization.Text("Đường đôi", "Disaccharide"),
                _ => tag
            };
            return sample.functionalGroups == null || sample.functionalGroups.Length == 0
                ? sample.Family : string.Join("  ·  ", Array.ConvertAll(sample.functionalGroups, Tag));
        }

        private void BuildOrganicLab()
        {
            var access = game.OrganicLab;
            if (!access.IsOpen)
            {
                organicFreeReady = DateTime.UtcNow >= access.NextFreeUtc;
                Row(LabLocalization.Text(
                    "Thử chất hữu cơ trong thực phẩm, mỹ phẩm và vật liệu quanh bạn. Mỗi lượt mở kéo dài đến khi thoát game.",
                    "Explore organic compounds in food, cosmetics and everyday materials. A visit lasts until you quit the game."), 60f, true);
                var freeLabel = organicFreeReady ? LabLocalization.Text("Có 1 lượt miễn phí mỗi 24 giờ", "One free visit every 24 hours")
                    : LabLocalization.Text("Lượt miễn phí tiếp theo · ", "Next free visit · ")
                        + DisplayTime(access.NextFreeUtc.ToString("O", CultureInfo.InvariantCulture));
                AddAction(Row(freeLabel, 50f), LabLocalization.Text("Mở miễn phí", "Open for free"),
                    () => OpenOrganicLab(true), 162f, organicFreeReady);
                var tokens = Row(LabLocalization.Text("Số dư · ", "Balance · ") + access.Tokens + " Lab Token", 50f);
                AddAction(tokens, LabLocalization.Text("Mở · 1 Lab Token", "Open · 1 Lab Token"),
                    () => OpenOrganicLab(false), 162f, access.Tokens > 0);
                var exchangePrice = OrganicLabAccess.TokenPriceCredits;
                AddAction(Row(LabLocalization.Text("Đổi ", "Exchange ") + exchangePrice
                        + LabLocalization.Text(" tín dụng trong game lấy 1 Lab Token", " in-game credits for 1 Lab Token"), 50f),
                    LabLocalization.Text("Đổi 1 Lab Token", "Get 1 Lab Token"),
                    () => OrganicAccessChanged(access.TryExchangeToken(), LabLocalization.Text("Đã đổi 1 Lab Token.", "Added 1 Lab Token.")),
                    162f, game.SafetySystem.Credits >= exchangePrice && access.Tokens < int.MaxValue);
                return;
            }

            Row(LabLocalization.Text(
                "Lấy mẫu → E tại khay → E tại bình. Kết hợp với thuốc thử trên kệ. Nhấn O để lấy mẫu tiếp.",
                "Take a sample → E at the tray → E at the flask. Combine with shelf reagents. Press O for another sample."), 46f, true);
            Row(LabLocalization.Text(
                "Este hóa Fischer · axit + ancol, H₂SO₄ và nhiệt     /     Xà phòng hóa · este + NaOH\n"
                + "Đường khử · Benedict/Fehling (Cu₂O đỏ gạch) hoặc Tollens (gương Ag)     /     Polyol · phức đồng xanh lam\n"
                + "Baeyer · KMnO₄ với limonene     /     Phenol · phức phenolat sắt(III) tím với FeCl₃",
                "Fischer esterification · acid + alcohol, H₂SO₄ and heat     /     Saponification · ester + NaOH\n"
                + "Reducing sugar · Benedict/Fehling (brick-red Cu₂O) or Tollens (Ag mirror)     /     Polyol · blue copper complex\n"
                + "Baeyer · KMnO₄ with limonene     /     Phenol · violet ferric phenolate with FeCl₃"), 93f);

            var filter = search.text.Trim();
            var language = CultureInfo.GetCultureInfo(LabLocalization.IsEnglish ? "en-US" : "vi-VN").CompareInfo;
            foreach (var sample in OrganicLabChemistry.Samples)
            {
                if (filter.Length > 0 && !Matches(sample.Chemical.Formula)
                    && language.IndexOf(sample.Name + " " + sample.Family + " " + FunctionalTags(sample) + " " + sample.structuralFormula + " " + sample.Source, filter,
                        CompareOptions.IgnoreCase | CompareOptions.IgnoreNonSpace) < 0) continue;
                if (!InPage()) continue;
                var formula = ChemicalFormulaFormatter.FormatFormula(sample.Chemical.Formula);
                var structure = ChemicalFormulaFormatter.FormatFormula(sample.structuralFormula);
                var row = Row(sample.Name + "   ·   " + formula
                    + (structure.Length == 0 || structure == formula ? "" : "   /   " + structure)
                    + "\n" + FunctionalTags(sample) + "   ·   " + sample.Source, 65f);
                AddAction(row, LabLocalization.Text("Lấy mẫu", "Take sample"),
                    () => game.TakeOrganicSample(sample.Chemical.Id), 130f);
            }
            if (matchingRows == 0) Row(LabLocalization.Text("Không tìm thấy mẫu.", "No matching samples."), 50f);
        }

        private void OpenOrganicLab(bool useFreeVisit) => OrganicAccessChanged(game.OrganicLab.TryOpen(useFreeVisit, DateTime.UtcNow),
            LabLocalization.Text("Lab tự do đã mở. Chọn mẫu để bắt đầu.", "Free Lab is open. Choose a sample to begin."));

        private void OrganicAccessChanged(bool success, string message) => game.OperationsChanged(success, success ? message
            : LabLocalization.Text("Chưa mở được lượt hoặc chưa lưu được giao dịch.", "The visit or exchange could not be saved or completed."));

        private void BuildStore()
        {
            var builtCount = game.Economy.BuiltModuleCount;
            var totalModules = LabEconomySystem.Modules.Count;
            var mode = Row(LabLocalization.Text("Kho lô ", "Storage ") + game.ProductBatches.Count + "/" + game.Economy.Capacity, 49f);
            AddModeButton(mode, LabLocalization.Text("Nguyên liệu", "Supplies"), StoreMode.Supplies, 122f);
            AddModeButton(mode, LabLocalization.Text("Thiết bị", "Gear"), StoreMode.Gear, 108f);
            AddModeButton(mode,
                LabLocalization.Text("Xây dựng Lab (", "Lab Builder (") + builtCount + "/" + totalModules + ")",
                StoreMode.Builder, 178f);
            AddModeButton(mode, LabLocalization.Text("Bán lô", "Sell batches"), StoreMode.Brokerage, 124f);

            switch (storeMode)
            {
                case StoreMode.Gear:
                    BuildEquipment();
                    return;
                case StoreMode.Builder:
                    BuildLabBuilder();
                    return;
                case StoreMode.Brokerage:
                    BuildBrokerage();
                    return;
                default:
                    BuildSupplies();
                    return;
            }
        }

        private void AddModeButton(Transform row, string label, StoreMode target, float width)
        {
            var btn = AddAction(row, label, () =>
            {
                storeMode = target;
                pageNumber = 0;
                Refresh(true);
            }, width);
            btn.gameObject.name = "Store mode " + target;
            var img = btn.GetComponent<Image>();
            if (img != null)
                img.color = storeMode == target ? new Color(.37f, .28f, .16f) : new Color(.155f, .177f, .205f);
            var text = btn.GetComponentInChildren<Text>();
            if (text != null)
            {
                text.resizeTextForBestFit = true;
                text.resizeTextMinSize = 11;
                text.resizeTextMaxSize = 15;
            }
        }

        private void BuildSupplies()
        {
            var filterRow = Box(content, "Supply category pills", new Color(.115f, .135f, .148f));
            filterRow.gameObject.AddComponent<LayoutElement>().preferredHeight = 40f;
            var pills = filterRow.gameObject.AddComponent<HorizontalLayoutGroup>();
            pills.padding = new RectOffset(8, 8, 4, 4);
            pills.spacing = 6f;
            pills.childControlWidth = true;
            pills.childControlHeight = true;
            pills.childForceExpandWidth = true;
            pills.childForceExpandHeight = true;
            AddCategoryPill(filterRow, SupplyCategory.All, LabLocalization.Text("Tất cả", "All"));
            AddCategoryPill(filterRow, SupplyCategory.Acid, LabLocalization.Text("Axit", "Acids"));
            AddCategoryPill(filterRow, SupplyCategory.Base, LabLocalization.Text("Bazơ", "Bases"));
            AddCategoryPill(filterRow, SupplyCategory.Salt, LabLocalization.Text("Muối", "Salts"));
            AddCategoryPill(filterRow, SupplyCategory.Metal, LabLocalization.Text("Kim loại", "Metals"));
            AddCategoryPill(filterRow, SupplyCategory.Other, LabLocalization.Text("Khác", "Other"));

            Row(LabLocalization.Text("Nguyên liệu", "Reagents"), 42f, true);
            foreach (var chemical in DesktopChemistryDatabase.AllChemicals) SupplyRow(chemical);
            foreach (var entry in game.Progression.Discoveries)
            {
                if (DesktopChemistryDatabase.GetChemical(entry.ChemicalId) != null) continue;
                var chemical = RuntimeChemicalRegistry.GetChemical(entry.ChemicalId);
                if (chemical != null) SupplyRow(chemical);
            }
            if (matchingRows == 0)
                Row(LabLocalization.Text("Không tìm thấy nguyên liệu phù hợp.", "No matching reagents."), 46f);
        }

        private void AddCategoryPill(Transform parent, SupplyCategory category, string label)
        {
            var btn = Action(parent, label, () =>
            {
                supplyCategory = category;
                pageNumber = 0;
                Refresh(true);
            });
            btn.gameObject.name = "Filter " + category;
            var img = btn.GetComponent<Image>();
            if (img != null)
                img.color = supplyCategory == category ? new Color(.22f, .44f, .41f) : new Color(.14f, .162f, .184f);
            var text = btn.GetComponentInChildren<Text>();
            if (text != null)
            {
                text.resizeTextForBestFit = true;
                text.resizeTextMinSize = 11;
                text.resizeTextMaxSize = 14;
            }
        }

        private static SupplyCategory ClassifyChemical(ChemicalDefinition chemical)
        {
            if (chemical == null) return SupplyCategory.Other;
            if (chemical.ModelKind == ChemicalModelKind.Metal) return SupplyCategory.Metal;
            var id = chemical.Id ?? "";
            if (id.EndsWith("-acid", StringComparison.Ordinal) || id == "hydrochloric-acid"
                || id == "sulfuric-acid" || id == "nitric-acid" || id == "acetic-acid")
                return SupplyCategory.Acid;
            if (id.EndsWith("-hydroxide", StringComparison.Ordinal) || id == "ammonia")
                return SupplyCategory.Base;
            if (id == "water" || id == "hydrogen-peroxide" || id.EndsWith("-dioxide", StringComparison.Ordinal)
                || id.EndsWith("-oxide", StringComparison.Ordinal))
                return SupplyCategory.Other;
            if (chemical.ModelKind == ChemicalModelKind.Crystals
                || id.EndsWith("-chloride", StringComparison.Ordinal)
                || id.EndsWith("-sulfate", StringComparison.Ordinal)
                || id.EndsWith("-sulfide", StringComparison.Ordinal)
                || id.EndsWith("-phosphate", StringComparison.Ordinal)
                || id.EndsWith("-nitrate", StringComparison.Ordinal)
                || id.EndsWith("-carbonate", StringComparison.Ordinal)
                || id.EndsWith("-iodide", StringComparison.Ordinal)
                || id.EndsWith("-permanganate", StringComparison.Ordinal)
                || id.StartsWith("synth-", StringComparison.Ordinal))
                return SupplyCategory.Salt;
            return SupplyCategory.Other;
        }

        private void BuildEquipment()
        {
            var credits = game.SafetySystem.Credits;
            var tools = Row(LabLocalization.Text("Thiết bị bảo hộ và bình dự phòng", "Protective equipment and spare vessels"), 52f, true);
            var ppeOwned = game.SafetySystem.RespiratorOwned;
            var ppeShort = !ppeOwned && credits < LabSafetySystem.RespiratorPrice;
            var ppeBtn = AddAction(tools,
                ppeOwned ? "PPE ✓"
                    : ppeShort ? ShortfallText(LabSafetySystem.RespiratorPrice - credits)
                        : "PPE · " + LabSafetySystem.RespiratorPrice,
                () =>
                {
                    if (ppeShort) { ShowShortfall(LabSafetySystem.RespiratorPrice - credits); return; }
                    Changed(game.Economy.BuyRespirator(), LabLocalization.Text("Đã mua mặt nạ.", "Respirator purchased."));
                },
                162f, !ppeOwned);
            ppeBtn.gameObject.name = "Buy respirator";
            if (ppeShort) StyleUnaffordable(ppeBtn);

            var spareFull = game.Economy.Spares >= game.Economy.MaxSpares;
            var spareShort = !spareFull && credits < LabEconomySystem.SparePrice;
            var spareBtn = AddAction(tools,
                spareShort ? ShortfallText(LabEconomySystem.SparePrice - credits)
                    : LabLocalization.Text("Bình · ", "Spare · ") + LabEconomySystem.SparePrice
                        + " (" + game.Economy.Spares + "/" + game.Economy.MaxSpares + ")",
                () =>
                {
                    if (spareShort) { ShowShortfall(LabEconomySystem.SparePrice - credits); return; }
                    Changed(game.Economy.BuySpare(), LabLocalization.Text("Đã thêm bình dự phòng.", "Spare vessel purchased."));
                },
                182f, !spareFull);
            spareBtn.gameObject.name = "Buy spare";
            if (spareShort) StyleUnaffordable(spareBtn);

            foreach (var item in LabEconomySystem.Upgrades)
            {
                var owned = game.Economy.Owns(item.Upgrade);
                var unlocked = game.Economy.Rank >= item.Rank;
                var shortCr = !owned && unlocked && credits < item.Price;
                var row = Row(item.Name + "  ·  " + LabLocalization.Text("Cấp ", "Rank ") + item.Rank, 48f, owned);
                var btn = AddAction(row,
                    owned ? "✓"
                        : !unlocked ? LabLocalization.Text("Cấp ", "Rank ") + item.Rank
                            : shortCr ? ShortfallText(item.Price - credits) : item.Price.ToString(),
                    () =>
                    {
                        if (shortCr) { ShowShortfall(item.Price - credits); return; }
                        Changed(game.Economy.BuyUpgrade(item.Upgrade), LabLocalization.Text("Đã lắp nâng cấp.", "Upgrade installed."));
                    },
                    162f, !owned && unlocked);
                btn.gameObject.name = "Upgrade " + item.Upgrade;
                if (shortCr) StyleUnaffordable(btn);
            }
        }

        private void BuildLabBuilder()
        {
            var economy = game.Economy;
            var credits = game.SafetySystem.Credits;
            Row(economy.BuiltModuleCount + " / " + LabEconomySystem.Modules.Count
                + LabLocalization.Text(" module đã xây dựng · hiển thị trực tiếp trong phòng lab 3D",
                    " modules built · installed live in the 3D laboratory"), 48f, true);
            foreach (var offer in LabEconomySystem.Modules)
            {
                var built = economy.HasModule(offer.Id);
                var unlocked = economy.Rank >= offer.Rank;
                var shortCr = !built && unlocked && credits < offer.Price;
                var badge = built
                    ? LabLocalization.Text("Đã lắp ✓", "Installed ✓")
                    : !unlocked ? LabLocalization.Text("Cấp ", "Rank ") + offer.Rank
                        : shortCr ? ShortfallText(offer.Price - credits)
                            : LabLocalization.Text("Sẵn sàng", "Ready");
                var text = offer.Name + "   ·   " + offer.StationLabel + "   ·   " + badge
                    + "\n" + offer.Benefit;
                var row = Row(text, 74f, built);
                var label = built
                    ? LabLocalization.Text("Đã lắp ✓", "Installed ✓")
                    : !unlocked ? LabLocalization.Text("Cấp ", "Rank ") + offer.Rank
                        : shortCr ? ShortfallText(offer.Price - credits)
                            : LabLocalization.Text("Xây dựng · ", "Build · ") + offer.Price;
                var btn = AddAction(row, label,
                    () =>
                    {
                        if (shortCr) { ShowShortfall(offer.Price - credits); return; }
                        Changed(game.BuildLabModule(offer.Id), LabLocalization.Text("Đã xây dựng: ", "Built: ") + offer.Name);
                    },
                    182f, !built && unlocked);
                if (shortCr) StyleUnaffordable(btn);
                btn.gameObject.name = "Build " + offer.Id;
                var btnText = btn.GetComponentInChildren<Text>();
                if (btnText != null)
                {
                    btnText.resizeTextForBestFit = true;
                    btnText.resizeTextMinSize = 11;
                    btnText.resizeTextMaxSize = 15;
                }
            }
        }

        private void MoveReceipt(int offset)
        {
            receiptOffset += offset;
            RefreshReceipt();
        }

        private void RefreshReceipt()
        {
            var receipts = game.Economy.Receipts;
            var latest = receipts.Count == 0 ? 0L : receipts[receipts.Count - 1].Serial;
            if (latest != lastReceiptSerial)
            {
                lastReceiptSerial = latest;
                receiptOffset = 0;
            }
            receiptOffset = Mathf.Clamp(receiptOffset, 0, Mathf.Max(0, receipts.Count - 1));
            var receipt = receipts.Count == 0 ? null : receipts[receipts.Count - 1 - receiptOffset];
            olderReceipt.interactable = receiptOffset + 1 < receipts.Count;
            newerReceipt.interactable = receiptOffset > 0;
            olderReceipt.GetComponentInChildren<Text>().text = LabLocalization.Text("‹  Phiếu trước", "‹  Older receipt");
            newerReceipt.GetComponentInChildren<Text>().text = LabLocalization.Text("Phiếu sau  ›", "Newer receipt  ›");
            receiptTitle.text = LabLocalization.Text("Phiếu giao dịch", "Trade receipt");
            receiptDate.text = receipt == null ? "" : "#" + receipt.Number + "  ·  " + DisplayTime(receipt.Utc);
            receiptItem.text = receipt?.ItemName ?? LabLocalization.Text("Chưa có phiếu", "No receipts yet");
            receiptType.text = receipt?.Kind switch
            {
                LabTradeKind.Supply => LabLocalization.Text("NHẬP NGUYÊN LIỆU", "REAGENT PURCHASE"),
                LabTradeKind.Brokerage => LabLocalization.Text("XUẤT LÔ SẢN PHẨM", "BATCH SALE"),
                LabTradeKind.SpareVessel or LabTradeKind.Respirator or LabTradeKind.Upgrade =>
                    LabLocalization.Text("NHẬP THIẾT BỊ", "EQUIPMENT PURCHASE"),
                LabTradeKind.BuildModule =>
                    LabLocalization.Text("XÂY DỰNG LAB", "LAB MODULE BUILT"),
                _ => ""
            };
            receiptDetails.text = receipt == null
                ? LabLocalization.Text("Phiếu sẽ in sau giao dịch đầu tiên.", "A receipt will print after the first trade.")
                : receipt.Grams <= 0d ? LabLocalization.Text("Số lượng  1", "Quantity  1")
                    : LabLocalization.Text("Khối lượng  ", "Mass  ") + receipt.Grams.ToString("0.###") + " g";
            if (receipt?.Kind == LabTradeKind.Brokerage)
            {
                var batch = receipt.BatchId ?? "";
                receiptDetails.text += "\n" + LabLocalization.Text("Tinh khiết  ", "Purity  ") + (receipt.PurityFraction * 100f).ToString("0.0") + "%"
                    + "\n" + LabLocalization.Text("Lô  ", "Batch  ") + batch.Substring(0, Math.Min(batch.Length, 8));
            }
            receiptChange.text = receipt == null ? ""
                : receipt.CreditChange.ToString("+0;−0;0") + LabLocalization.Text(" tín dụng", " credits");
            receiptChange.color = receipt != null && receipt.CreditChange > 0 ? new Color(.17f, .33f, .23f) : LabTheme.Ink;
            receiptBalance.text = receipt == null ? ""
                : LabLocalization.Text("Số dư  ", "Balance  ") + receipt.Balance;
        }

        private void SupplyRow(ChemicalDefinition chemical)
        {
            if (supplyCategory != SupplyCategory.All && ClassifyChemical(chemical) != supplyCategory) return;
            if (!Matches(chemical.Formula) || !InPage()) return;
            var stock = game.Economy.StockFor(chemical.Id);
            var credits = game.SafetySystem.Credits;
            var formatted = ChemicalFormulaFormatter.FormatFormula(chemical.Formula);
            var label = formatted + "  ·  " + LabLocalization.Text("Tồn ", "Stock ")
                + (double.IsInfinity(stock) ? "∞" : stock.ToString("0.0") + " g");
            var row = Row(label, 49f);
            foreach (var amount in new[] { 25, 100, 250 })
            {
                var quote = game.Economy.BuyPrice(chemical.Id, amount);
                var shortCr = quote >= 0 && credits < quote;
                var btnText = quote < 0 ? LabLocalization.Text("Khóa", "Locked")
                    : shortCr ? amount + " g · " + ShortfallText(quote - credits)
                        : amount + " g · " + quote;
                var action = AddAction(row, btnText,
                    () =>
                    {
                        if (shortCr) { ShowShortfall(quote - credits); return; }
                        Changed(game.Economy.Buy(chemical.Id, amount), LabLocalization.Text("Đã nhập ", "Purchased ") + amount + " g " + formatted);
                    },
                    shortCr ? 152f : 126f, quote >= 0);
                if (shortCr) StyleUnaffordable(action);
                action.gameObject.name = "Buy " + chemical.Id + " " + amount;
            }
            AddAction(row, LabLocalization.Text("Lấy mẫu", "Take sample"),
                () => game.TakeSupplySample(chemical.Id), 114f, stock >= 1d);
        }

        private void BuildBrokerage()
        {
            Row(LabLocalization.Text("Giá = đơn giá × gam × tinh khiết × độ hiếm/bậc", "Price = base value × grams × purity × rarity/depth"), 48f, true);
            if (game.ProductBatches.Count == 0) Row(LabLocalization.Text("Kho lô trống.", "Batch storage is empty."), 47f);
            foreach (var batch in game.ProductBatches)
            {
                if (!Matches(batch.Formula) || !InPage()) continue;
                var row = Row(BatchLabel(batch), 63f);
                var amount = Field(row, (batch.AvailableGrams * .5d).ToString("0.###", CultureInfo.InvariantCulture), true);
                var unit = amount.gameObject.AddComponent<LayoutElement>();
                unit.preferredWidth = 108f;
                var all = game.Economy.SellPrice(batch, batch.AvailableGrams);
                var partial = AddAction(row, "", () => Sell(batch.BatchId, ParseMass(amount.text)), 143f);
                partial.gameObject.name = "Sell " + batch.BatchId;
                var partialText = partial.GetComponentInChildren<Text>();
                System.Action update = () => partialText.text = LabLocalization.Text("Bán · ", "Sell · ")
                    + game.Economy.SellPrice(batch, ParseMass(amount.text));
                amount.onValueChanged.AddListener(_ => update());
                update();
                AddAction(row, LabLocalization.Text("Bán hết · ", "Sell all · ") + all,
                    () => Sell(batch.BatchId, batch.AvailableGrams), 155f);
            }
        }

        private void Sell(string id, double grams)
        {
            var success = game.Economy.TrySell(id, grams, out var credits);
            Changed(success, credits > 0 ? LabLocalization.Text("Đã bán lô · +", "Batch sold · +") + credits
                : LabLocalization.Text("Đã bán. Phần lẻ tín dụng được cộng dồn.", "Sold. Fractional credit carries forward."));
        }

        private void BuildJournal()
        {
            var p = game.Progression;
            var summary = Row(p.MatrixCount + "/" + CompoundGenerationMatrix.UniqueFormulaCount + LabLocalization.Text(" hợp chất", " compounds")
                + "     " + p.CuratedCount + "/" + DesktopChemistryDatabase.AllReactions.Count + LabLocalization.Text(" chuẩn", " curated")
                + "     " + p.RedoxCount + "/" + RedoxReactionEngine.RuleCount + " redox"
                + "     " + p.ObservedCount + LabLocalization.Text(" phản ứng đã ghi", " reactions logged"), 56f, true);
            AddAction(summary, journalReactions ? LabLocalization.Text("Xem hợp chất", "View compounds")
                    : LabLocalization.Text("Bảng phương trình", "Equation board"),
                () => { journalReactions = !journalReactions; pageNumber = 0; Refresh(true); }, 194f);
            if (journalReactions)
            {
                BuildEquationBoard(p.ObservedReactions);
                return;
            }
            foreach (var entry in p.Discoveries)
            {
                if (!Matches(entry.Formula) || !InPage()) continue;
                var text = new StringBuilder(BatchLabel(entry)).Append("  ·  ").Append(
                    entry.Confidence == CompoundConfidence.Reviewed
                        ? LabLocalization.Text("Đã duyệt", "Reviewed") : LabLocalization.Text("Suy diễn", "Derived"));
                if (entry.MatrixBacked)
                    text.Append("  ·  ").Append(LabLocalization.Text("Hồ sơ ma trận", "Matrix profile"));
                foreach (var step in entry.Lineage)
                    if (!string.IsNullOrEmpty(step.Equation)) text.Append('\n').Append(ChemicalFormulaFormatter.FormatEquation(step.Equation));
                if (entry.Lineage.Count == 0) text.Append('\n').Append(ChemicalFormulaFormatter.FormatEquation(entry.SourceEquation));
                Row(text.ToString(), Mathf.Min(266f, 46f + 25f * Mathf.Max(1, entry.Lineage.Count)));
            }
        }

        private void BuildEquationBoard(IReadOnlyList<LabReactionRecord> history)
        {
            var page = new List<LabReactionRecord>(PageSize);
            LabReactionRecord selected = null;
            for (var i = history.Count - 1; i >= 0; i--)
            {
                var entry = history[i];
                if (!Matches(entry.Product) || !InPage()) continue;
                page.Add(entry);
                if (entry.Id == selectedReactionId) selected = entry;
            }
            if (selected == null && page.Count > 0) selected = page[0];
            var board = new LabEquationBoard(content, "Journal equation board", font, monoFont, 66);
            board.Root.gameObject.AddComponent<LayoutElement>().preferredHeight = 268f;
            var heading = LabLocalization.Text("Phương trình đã ghi", "Recorded equation");
            // History keeps the original equation but no environment snapshot. Only
            // recover conditions from an unchanged catalogue entry, never re-run it.
            ReactionOutcome annotations = null;
            var definition = selected == null ? null : DesktopChemistryDatabase.GetReaction(selected.Id);
            if (definition != null && definition.Equation == selected.Equation)
            {
                annotations = new ReactionOutcome { Reaction = definition, Equation = selected.Equation };
                ReactionConditionEngine.Annotate(annotations);
            }
            board.Write(selected == null ? heading : heading + "   ·   " + ChemicalFormulaFormatter.FormatFormula(selected.Product), selected?.Equation,
                selected == null ? "" : ReactionOrigin(selected) + "   ·   " + DisplayTime(selected.FirstUtc), annotations);
            foreach (var entry in page)
            {
                var row = Row(ChemicalFormulaFormatter.FormatFormula(entry.Product) + "   ·   " + ReactionOrigin(entry) + "   ·   " + DisplayTime(entry.FirstUtc),
                    49f, entry == selected);
                var read = AddAction(row, LabLocalization.Text("Đọc trên bảng", "Read on board"), () =>
                {
                    selectedReactionId = entry.Id;
                    Refresh(true);
                }, 165f, entry != selected);
                read.gameObject.name = "Read equation " + entry.Id;
            }
        }

        private static string ReactionOrigin(LabReactionRecord entry) => entry.Redox ? "Redox"
            : entry.Derived ? LabLocalization.Text("Suy diễn", "Derived") : LabLocalization.Text("Đã duyệt", "Curated");

        private void BuildSafety()
        {
            var safety = game.SafetySystem;
            var row = Row(LabLocalization.Text("Tủ hút ", "Hood ") + (safety.FumeHoodFanOn ? "ON" : "OFF")
                + "  ·  PPE " + (safety.RespiratorEquipped ? "✓" : "—") + LabLocalization.Text("  ·  Hệ rửa ", "  ·  Trap ")
                + (safety.GasTrapConnected ? "✓" : "—"), 51f, true);
            AddAction(row, LabLocalization.Text("Đổi quạt", "Toggle fan"), () => { game.ToggleFumeHoodFan(); Refresh(false); });
            AddAction(row, LabLocalization.Text("Đổi hệ rửa", "Toggle trap"), () => { game.ToggleGasTrap(); Refresh(false); });
            foreach (var station in new[] { LabStation.Workbench, LabStation.FumeHood })
            {
                if (!game.Catastrophes.Broken(station)) continue;
                var seconds = Mathf.CeilToInt(game.Catastrophes.TimeToRepair(station));
                var repair = Row(Station(station) + " · " + LabLocalization.Text("Cần thay bình", "Vessel replacement required") + " · " + seconds + " s", 52f);
                var useSpare = seconds > 0 && game.Economy.Spares > 0;
                AddAction(repair, useSpare ? LabLocalization.Text("Dùng 1 bình", "Use 1 spare")
                    : LabLocalization.Text("Dọn & thay", "Clean & replace"),
                    () =>
                    {
                        if (game.RepairStation(station))
                            Changed(true, LabLocalization.Text("Đã phục hồi trạm.", "Station restored."));
                        else
                        {
                            var left = Mathf.CeilToInt(game.Catastrophes.TimeToRepair(station));
                            game.OperationsChanged(false, LabLocalization.Text("Chưa thể thay ngay · chờ ", "Cannot replace yet · wait ")
                                + left + LabLocalization.Text(" s hoặc mua bình dự phòng trong Cửa hàng.", " s or buy a spare vessel in the Shop."));
                        }
                    });
            }
            if (game.Progression.Incidents.Count == 0)
                Row(LabLocalization.Text("Chưa có sự cố được ghi lại.", "No incidents have been recorded."), 50f);
            for (var i = game.Progression.Incidents.Count - 1; i >= 0; i--)
            {
                var record = game.Progression.Incidents[i];
                if (!InPage()) continue;
                var title = LabCatastropheSystem.TriggerName(record.Catastrophe) + " "
                    + ChemicalFormulaFormatter.FormatFormula(record.Formula) + " · " + Station(record.Station);
                var cost = LabLocalization.Text("Sức khỏe −", "Health −") + record.HealthLost.ToString("0.0")
                    + " · " + LabLocalization.Text("Tín dụng −", "Credits −") + record.CreditsLost
                    + (record.Protected ? LabLocalization.Text(" · Có bảo vệ", " · Protected") : "")
                    + (record.Evacuated ? LabLocalization.Text(" · Đã sơ tán", " · Evacuated") : "");
                Row(title + "  ·  " + DisplayTime(record.Utc) + "\n" + cost + "\n" + LabCatastropheSystem.Lesson(record.Catastrophe), 95f);
            }
        }

        private static string ObjectiveRequirements(ResearchObjective objective)
        {
            var text = new StringBuilder();
            if (!objective.Observe)
                text.Append('≥').Append(objective.Grams.ToString("0.##")).Append(" g   ·   ≥").Append((objective.Purity * 100f).ToString("0")).Append('%');
            if (objective.RequiresHood) Require(LabLocalization.Text("Tủ hút + quạt + hệ rửa", "Hood + fan + trap"));
            if (objective.RequiresPpe) Require("PPE");
            if (objective.NoHealthLoss) Require(LabLocalization.Text("Không mất sức khỏe", "No health loss"));
            if (objective.MinDepth > 1) Require(LabLocalization.Text("Bậc ", "Depth ") + objective.MinDepth);
            if (text.Length > 0) text.Append('\n');
            var inputStart = text.Length;
            if (objective.MinDepth > 1)
            {
                text.Append("I · ").Append(objective.AncestorFormula);
                if (objective.Formula == "CuO") text.Append(LabLocalization.Text(" · Dùng điều kiện gia nhiệt ở bảng bình.", " · Follow the vessel's thermal condition."));
                else text.Append(" + H₂SO₄");
                return text.ToString();
            }
            foreach (var input in objective.Inputs)
            {
                if (objective.RetainBatch && input.ChemicalId == "sulfuric-acid") continue;
                var chemical = RuntimeChemicalRegistry.GetChemical(input.ChemicalId);
                if (chemical == null) continue;
                if (text.Length > inputStart) text.Append("  +  ");
                text.Append(chemical.Formula);
            }
            var hint = objective.ReactionId switch
            {
                "peroxide-decomposition" => LabLocalization.Text("Giữ xúc tác trong bình.", "Retain the catalyst in the vessel."),
                "redox-copper-sulfuric" => LabLocalization.Text("Xem điều kiện chặn trong Inspector.", "Check the blocked conditions in the inspector."),
                "redox-copper-nitric-dilute" => LabLocalization.Text("F8 pha loãng bình trước khi nạp mẫu cuối.", "Use F8 to dilute the vessel before charging the final sample."),
                "redox-copper-nitric-concentrated" => LabLocalization.Text("Đối chiếu nhánh nồng độ trong Inspector.", "Check the concentration branch in the inspector."),
                _ => null
            };
            if (hint != null) text.Append('\n').Append(hint);
            return text.ToString();

            void Require(string value)
            {
                if (text.Length > 0) text.Append("  ·  ");
                text.Append(value);
            }
        }

        private static string BatchLabel(SynthesizedBatch b) => ChemicalFormulaFormatter.FormatFormula(b.Formula)
            + "  ·  " + b.AvailableGrams.ToString("0.###")
            + " g  ·  " + (b.PurityFraction * 100f).ToString("0.0") + "%"
            + LabLocalization.Text("  ·  bậc ", "  ·  depth ") + b.SynthesisDepth;

        internal static string Station(LabStation station) => station == LabStation.FumeHood
            ? LabLocalization.Text("Tủ hút", "Fume hood") : LabLocalization.Text("Bàn trung tâm", "Workbench");
        private static string DisplayTime(string value) =>
            DateTime.TryParse(value, CultureInfo.InvariantCulture, DateTimeStyles.RoundtripKind, out var time)
                ? time.ToLocalTime().ToString("g", CultureInfo.GetCultureInfo(LabLocalization.IsEnglish ? "en-US" : "vi-VN")) : "";
        private bool Matches(string formula) => string.IsNullOrWhiteSpace(search.text)
            || ChemicalOpticalCatalog.FormulaKey(formula).IndexOf(ChemicalOpticalCatalog.FormulaKey(search.text), StringComparison.OrdinalIgnoreCase) >= 0;

        private static string ShortfallText(int missing) =>
            LabLocalization.Text("Thiếu ", "Need ") + missing + " cr";

        private void ShowShortfall(int missing) =>
            game.OperationsChanged(false, LabLocalization.Text("Không đủ tín dụng · còn thiếu ", "Insufficient credits · need ")
                + missing + LabLocalization.Text(" tín dụng.", " more credits."));

        private static void StyleUnaffordable(Button button)
        {
            if (button == null) return;
            var img = button.GetComponent<Image>();
            if (img != null) img.color = new Color(.22f, .16f, .16f, 1f);
            var text = button.GetComponentInChildren<Text>();
            if (text != null) text.color = LabTheme.WithAlpha(LabTheme.UiWarningAmber, .92f);
        }

        private static GameObject FindChildByName(Transform root, string targetName)
        {
            for (var i = 0; i < root.childCount; i++)
            {
                var child = root.GetChild(i);
                // Destroy is deferred until end of frame. The old controls still
                // have the same names during the current refresh.
                if (!child.gameObject.activeSelf) continue;
                if (string.Equals(child.name, targetName, StringComparison.Ordinal)) return child.gameObject;
                var nested = FindChildByName(child, targetName);
                if (nested != null) return nested;
            }
            return null;
        }

        private void Changed(bool success, string message)
        {
            game.OperationsChanged(success, success ? message
                : LabLocalization.Text("Chưa đủ điều kiện hoặc tín dụng. Kiểm tra lô và số dư.", "Check the requirements, batch mass and balance."));
        }

        private RectTransform Paper(Transform parent, string name, bool torn = false)
        {
            var paper = Rect(parent, name);
            var surface = torn ? paper.gameObject.AddComponent<LabReceiptPaper>() : paper.gameObject.AddComponent<RawImage>();
            surface.texture = paperStock;
            surface.color = paperStock == null ? LabTheme.Paper : Color.white;
            surface.raycastTarget = false;
            var shadow = paper.gameObject.AddComponent<Shadow>();
            shadow.effectColor = new Color(.014f, .019f, .021f, .70f);
            shadow.effectDistance = new Vector2(3f, -4f);
            return paper;
        }

        private Text Print(Transform page, string value, int size, float x0, float y0, float x1, float y1,
            bool heading = false, bool mono = false)
        {
            var text = Label(page, value, size, LabTheme.Ink);
            text.font = heading ? documentFont : mono ? monoFont : font;
            text.fontStyle = heading ? FontStyle.Bold : FontStyle.Normal;
            text.lineSpacing = 1.10f;
            text.resizeTextForBestFit = true;
            text.resizeTextMinSize = Mathf.Max(13, size * 2 / 3);
            text.resizeTextMaxSize = size;
            Anchor(text.rectTransform, x0, y0, x1, y1);
            return text;
        }

        private static void PaperRule(Transform page, float y, float left = .095f, float right = .905f)
        {
            var rule = Box(page, "Printed line", new Color(.37f, .35f, .29f, .44f));
            Anchor(rule, left, y, right, y);
            rule.sizeDelta = new Vector2(0f, 1.4f);
            rule.GetComponent<Image>().raycastTarget = false;
        }

        private RectTransform Row(string text, float height, bool highlighted = false)
        {
            var row = Box(content, "Operations row", highlighted ? new Color(.13f, .145f, .16f) : new Color(.096f, .11f, .132f));
            row.gameObject.AddComponent<LayoutElement>().preferredHeight = height;
            var layout = row.gameObject.AddComponent<HorizontalLayoutGroup>();
            layout.padding = new RectOffset(12, 9, 4, 4);
            layout.childForceExpandWidth = false;
            layout.childForceExpandHeight = true;
            layout.childControlWidth = true;
            layout.childControlHeight = true;
            layout.spacing = 7f;
            var label = Label(row, text, highlighted ? 18 : 17, highlighted ? LabTheme.UiBorderGlow : LabTheme.UiText);
            label.resizeTextForBestFit = true;
            label.resizeTextMinSize = 13;
            label.resizeTextMaxSize = label.fontSize;
            label.gameObject.AddComponent<LayoutElement>().flexibleWidth = 1f;
            return row;
        }

        private Button AddAction(Transform row, string text, System.Action callback,
            float width = 144f, bool enabled = true)
        {
            var button = Action(row, text, callback);
            var size = button.gameObject.AddComponent<LayoutElement>();
            size.preferredWidth = width;
            button.interactable = enabled;
            return button;
        }

        private Button Action(Transform holder, string text, System.Action callback)
        {
            var rect = Box(holder, "Operations action", new Color(.24f, .28f, .31f));
            var button = rect.gameObject.AddComponent<Button>();
            var colors = button.colors;
            colors.normalColor = new Color(.70f, .72f, .74f, 1f);
            colors.highlightedColor = new Color(1f, .92f, .68f, 1f);
            colors.selectedColor = new Color(.74f, 1f, .95f, 1f);
            colors.pressedColor = new Color(.50f, .54f, .58f, 1f);
            button.colors = colors;
            button.targetGraphic = rect.GetComponent<Image>();
            var label = Label(rect, text, 16, LabTheme.UiText, TextAnchor.MiddleCenter);
            Anchor((RectTransform)label.transform, .036f, 0f, .964f, 1f);
            button.onClick.AddListener(() => callback());
            return button;
        }

        private InputField Field(Transform holder, string initial, bool number)
        {
            var rect = Box(holder, "Operations input", new Color(.13f, .15f, .18f));
            var input = rect.gameObject.AddComponent<InputField>();
            var placeholder = Label(rect, number ? "g" : "", 17, LabTheme.UiTextDim);
            Anchor((RectTransform)placeholder.transform, .06f, 0f, .96f, 1f);
            var typed = Label(rect, "", 17, LabTheme.UiText);
            Anchor((RectTransform)typed.transform, .06f, 0f, .96f, 1f);
            typed.horizontalOverflow = HorizontalWrapMode.Overflow;
            input.placeholder = placeholder;
            input.textComponent = typed;
            input.targetGraphic = rect.GetComponent<Image>();
            input.characterLimit = number ? 13 : 48;
            input.text = initial;
            return input;
        }

        private Text Label(Transform root, string value, int size, Color color, TextAnchor alignment = TextAnchor.MiddleLeft)
        {
            var label = Rect(root, "Operations text").gameObject.AddComponent<Text>();
            label.font = font;
            label.fontSize = size;
            label.color = color;
            label.alignment = alignment;
            label.verticalOverflow = VerticalWrapMode.Truncate;
            label.supportRichText = false;
            label.raycastTarget = false;
            label.text = value;
            return label;
        }

        private static RectTransform Rect(Transform holder, string name)
        {
            var item = new GameObject(name, typeof(RectTransform));
            item.layer = holder.gameObject.layer;
            item.transform.SetParent(holder, false);
            return (RectTransform)item.transform;
        }

        private static RectTransform Box(Transform holder, string name, Color tint)
        {
            var rect = Rect(holder, name);
            rect.gameObject.AddComponent<Image>().color = tint;
            return rect;
        }

        private static void Anchor(RectTransform rect, float x0, float y0, float x1, float y1)
        {
            rect.anchorMin = new Vector2(x0, y0); rect.anchorMax = new Vector2(x1, y1);
            rect.offsetMin = Vector2.zero; rect.offsetMax = Vector2.zero;
        }

        private static double ParseMass(string value) =>
            double.TryParse(value.Replace(',', '.'), NumberStyles.AllowDecimalPoint, CultureInfo.InvariantCulture, out var grams) ? grams : 0d;
    }

    internal sealed class LabReceiptPaper : RawImage
    {
        protected override void OnPopulateMesh(VertexHelper mesh)
        {
            mesh.Clear();
            const int cuts = 36;
            var rect = GetPixelAdjustedRect();
            Color32 tint = color;
            for (var i = 0; i <= cuts; i++)
            {
                var u = (float)i / cuts;
                var x = Mathf.Lerp(rect.xMin, rect.xMax, u);
                var tear = i % 2 == 0 ? 1f : 5f;
                mesh.AddVert(new Vector3(x, rect.yMin + tear), tint, new Vector2(u, 0f));
                mesh.AddVert(new Vector3(x, rect.yMax - tear), tint, new Vector2(u, 1f));
                if (i == 0) continue;
                var start = 2 * (i - 1);
                mesh.AddTriangle(start, start + 1, start + 3);
                mesh.AddTriangle(start, start + 3, start + 2);
            }
        }
    }
}
