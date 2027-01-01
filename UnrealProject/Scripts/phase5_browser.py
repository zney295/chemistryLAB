"""Open the Phase 5 review directly from disk and exercise every gallery and matrix link."""
from phase5_run import reports, project, save
import sys
from pathlib import Path
from urllib.parse import unquote
sys.path.insert(0,str(project/'Saved/RCBrowser'))
from playwright.sync_api import sync_playwright

with sync_playwright() as engine:
    browser=engine.chromium.launch(channel='msedge',headless=True,args=['--disable-gpu','--allow-file-access-from-files'])
    page=browser.new_page(viewport=dict(width=1440,height=1000))
    errors=[]
    page.on('pageerror',lambda exc:errors.append(str(exc)))
    page.on('requestfailed',lambda req:errors.append([req.url,req.failure]))
    page.set_default_timeout(15000)
    page.goto((reports/'index.html').as_uri())
    page.wait_for_function("()=>[...document.images].every(i=>i.complete && i.naturalWidth>=1280)")
    page.screenshot(path=str(project/'Saved/Phase5Review.png'))
    for link in page.locator('a[href]').evaluate_all("items=>items.map(a=>a.getAttribute('href'))"):
        if link.startswith('#'):
            assert page.locator(link).count()==1,link
        else:
            assert (reports/unquote(link)).exists(),link
    def loaded():
        page.wait_for_function('''()=>{const i=document.querySelector("#mainShot");
            return i.complete && i.naturalWidth>=1280 && i.currentSrc===document.querySelector("#full").href}''')
    pairs=page.locator('#duo option').count()
    for i in range(pairs):
        page.select_option('#duo',index=i)
        page.wait_for_function('''()=>["left","right"].every(s=>{
            const img=document.getElementById(s+"Shot"), link=document.getElementById(s+"Caption");
            return img.complete && img.naturalWidth>=1280 && img.currentSrc===link.href
        })''')
        page.press('#edge','ArrowRight')
        assert page.locator('#split').evaluate("e=>e.style.getPropertyValue('--edge')")=='51%'
        if not i: page.locator('.compare').screenshot(path=str(project/'Saved/Phase5Compare.png'))
    count=page.locator('#run option').count()
    for i in range(count):
        page.select_option('#run',index=i)
        loaded()
        page.click('#next')
        loaded()
    matrix=page.locator('button[data-run]')
    for i in range(matrix.count()):
        button=matrix.nth(i)
        button.evaluate('e=>e.click()')
        loaded()
        assert page.input_value('#lang')==button.get_attribute('data-lang')
        assert page.input_value('#run')==button.get_attribute('data-run')
        assert page.input_value('#page')==button.get_attribute('data-page')
    for w in [1440,1024,390]:
        page.set_viewport_size(dict(width=w,height=900))
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth'),w
    assert not errors,errors
    save(reports/'DashboardTest.json',dict(status='passed',galleries=count,matrix_links=matrix.count(),comparisons=pairs,widths=[1440,1024,390],errors=errors))
    print('Offline review',count,'galleries,',matrix.count(),'matrix links')
    browser.close()
