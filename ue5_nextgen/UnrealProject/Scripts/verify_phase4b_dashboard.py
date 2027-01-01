"""Open the offline bundle in Edge. Requires playwright, no external service."""
import json
from pathlib import Path
import sys

project=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(project/"Saved/RCBrowser"))
from playwright.sync_api import sync_playwright

out=project.parent/"Reports/Phase4B"
with sync_playwright() as engine:
    browser=engine.chromium.launch(channel="msedge",headless=True,args=["--disable-gpu","--allow-file-access-from-files"])
    page=browser.new_page(viewport={"width":1440,"height":1000})
    errors=[]
    page.on("pageerror",lambda exc:errors.append(str(exc)))
    page.on("requestfailed",lambda req:errors.append(req.url))
    page.goto((out/"index.html").as_uri())
    page.set_default_timeout(8000)
    def check(which):
        page.wait_for_function(f"()=>Array.from(document.querySelectorAll('#{which} img')).every(i=>i.complete && i.naturalWidth>=1280)")
        assert page.locator("#"+which+" img").count()>=2
    for tier in range(3):
        page.locator("#tier button").nth(tier).click()
        for group in range(6):
            page.locator("#groups button").nth(group).click()
            check("photos")
    page.locator("#tier button").first.click()
    page.locator("#groups button").first.click()
    page.locator("#hood summary").click()
    check("wipe")
    page.locator("#split").fill("31")
    assert page.locator("#wipe").evaluate("el=>el.style.getPropertyValue('--split')")=="31%"
    page.locator("#hood summary").click()
    checked=set()
    for i in range(12):
        page.select_option("#language",index=i)
        page.select_option("#page",index=i)
        check("views")
        assert page.locator("#views img").count()==4
        files=page.locator("#cases a").evaluate_all("els=>els.map(el=>el.getAttribute('href'))")
        assert len(files)==48
        for file in files:
            assert (out/file).is_file(),file
            checked.add(file)
    assert len(checked)==576
    page.locator("#coverage summary").click()
    for width in (390,1024,1440):
        page.set_viewport_size({"width":width,"height":900})
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
    page.evaluate("window.scrollTo(0,0)")
    page.screenshot(path=str(project/"Saved/DashboardRC.png"))
    assert not errors,errors
    browser.close()
    (out/"Dashboard.json").write_text(json.dumps(dict(engine="Edge",file=True,groups=18,linked_screens=len(checked),locale_switches=12,
        screen_switches=12,widths=[390,1024,1440],errors=errors),indent=2),encoding="utf8")
    print("PASS offline Edge")
