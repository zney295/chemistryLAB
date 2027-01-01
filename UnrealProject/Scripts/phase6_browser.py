"""Exercise every local comparison and check UTF-8 and native image sizes."""
import json
import sys
from pathlib import Path
project = Path(__file__).resolve().parents[1]
root=project.parent/"Reports/Phase6_Optics"
sys.path.insert(0,str(project/"Saved/RCBrowser"))
from playwright.sync_api import sync_playwright

with sync_playwright() as p:
    b=p.chromium.launch(channel="msedge",headless=True,args=["--disable-gpu","--allow-file-access-from-files"])
    page=b.new_page(viewport={"width":1360,"height":940})
    errors=[]
    page.on("pageerror",lambda error:errors.append(str(error)))
    page.on("requestfailed",lambda req:errors.append(req.url))
    page.goto((root/"index.html").as_uri())
    assert page.locator("#metrics tr").count()==5
    assert "Kính và dung dịch" in page.title() or "Kính và dung dịch" in page.locator("h1").inner_text()
    total=0
    for pair,count in enumerate((15,15,20,20,20)):
        page.select_option("#pair",index=pair)
        assert page.locator("#scene option").count()==count
        for i in range(count):
            page.select_option("#scene",index=i)
            widths=page.evaluate("""async () => Promise.all(["before","after"].map(id=>document.getElementById(id)).map(async img=>{
                await img.decode();return img.naturalWidth;
            }))""")
            assert widths==[[1920,1920],[1280,1280],[1920,1920],[1280,1920],[1920,1920]][pair]
            total+=1
    page.locator("#slider").press("End")
    assert page.eval_on_selector("#stage","s=>s.style.getPropertyValue('--pct')")=="100%"
    page.locator("#slider").press("Home")
    assert page.eval_on_selector("#stage","s=>s.style.getPropertyValue('--pct')")=="0%"
    page.click("#next")
    assert page.eval_on_selector("#scene","e=>e.selectedIndex")==0
    page.click("#prev")
    assert page.eval_on_selector("#scene","e=>e.selectedIndex")==19
    for width in (360,1280,1920):
        page.set_viewport_size({"width":width,"height":900})
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
    for i in range(3):
        page.select_option("#benchmark",index=i)
        assert page.locator("#metrics tr").count()==5
    for link in page.locator("a").all():
        assert (root/link.get_attribute("href")).is_file()
    assert not errors,errors
    b.close()
    (root/"Browser.json").write_text(json.dumps(dict(pairs=total,images=2*total,errors=errors),indent=2),"utf8")
    print("PHASE6_BROWSER_PASS",total)
