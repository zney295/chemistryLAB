// From ue5_nextgen with playwright-core on NODE_PATH. No web server is needed.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {resolve} = require('node:path');
const {pathToFileURL} = require('node:url');
const {chromium} = require('playwright-core');

const viewports = [360, 780, 1280, 1920, 2560];
const chrome = process.env.CHROME_PATH || 'C:/Program Files/Google/Chrome/Application/chrome.exe';

async function readShot(page) {
    return page.evaluate(async () => {
        const img = document.getElementById('current');
        const prior = document.getElementById('prior');
        await img.decode();
        if (!prior.hidden) await prior.decode();
        return {
            path: img.src.split('/VisualReview/').pop(),
            resolution: [img.naturalWidth, img.naturalHeight],
            compare: !prior.hidden,
            full: img.src === document.getElementById('full').href,
            selected: document.querySelector('nav button[aria-pressed=true]').textContent ===
                      document.getElementById('heading').textContent
        };
    });
}

async function check(page) {
    const errors = [], photos = new Set();
    page.on('pageerror', error => errors.push(String(error)));
    page.on('requestfailed', request => errors.push(request.url()));
    await page.goto(pathToFileURL(resolve('Reports/UI_review.html')).href);
    const shots = page.locator('nav button');
    const groups = page.locator('.sections button');
    const folders = await page.locator('#screen option').evaluateAll(options => options.map(o => o.value));
    assert.equal(await groups.count(), 6);
    assert.equal(folders.length, 37);
    let sliders = 0;
    for (const [index, folder] of folders.entries()) {
        await page.selectOption('#screen', {index});
        await readShot(page);
        const size = folder ? folder.match(/_(\d+)x(\d+)_/).slice(1).map(Number) : [1920, 1080];
        for (let i = 0; i < await groups.count(); ++i) {
            await groups.nth(i).click();
            await readShot(page);
            for (let j = 0; j < await shots.count(); ++j) {
                await shots.nth(j).click();
                const info = await readShot(page);
                assert.ok(info.selected && info.full, info.path);
                assert.equal(info.path, folder + info.path.split('/').pop());
                assert.deepEqual(info.resolution, size, info.path);
                assert.ok(!photos.has(info.path), info.path);
                photos.add(info.path);
                if (info.compare) {
                    assert.equal(folder, '');
                    const valid = await page.evaluate(() => {
                        const slider = document.getElementById('ratio');
                        slider.value = 51;
                        slider.dispatchEvent(new Event('input'));
                        return document.getElementById('prior').style.clipPath.includes('51%');
                    });
                    assert.ok(valid, info.path);
                    ++sliders;
                }
            }
        }
    }
    assert.equal(photos.size, folders.length * 50);
    assert.equal(sliders, 17);
    await page.selectOption('#screen', {index: 0});
    for (const name of ['20_Equipment_Shop', '10_Shop', '48_Protection', '43_Title', '07_Lobby']) {
        await page.goto(pathToFileURL(resolve('Reports/UI_review.html')).href+'#'+name.slice(0, 2));
        await page.waitForSelector('#current[src$="'+name+'.png"]');
        const info = await readShot(page);
        assert.equal(info.path, name+'.png');
        assert.ok(info.compare && info.full && info.selected, name);
        assert.equal(await page.locator('#ratio').inputValue(), '100');
        assert.ok((await page.locator('#prior').getAttribute('src')).endsWith('BeforeSplit/'+name+'.png'));
    }
    await page.goto(pathToFileURL(resolve('Reports/UI_review.html')).href+'#20');
    await page.waitForSelector('#current[src$="20_Equipment_Shop.png"]');
    await readShot(page);
    fs.mkdirSync('UnrealProject/Saved/GalleryTests', {recursive: true});
    for (const width of [1440, 390]) {
        await page.setViewportSize({width, height: 930});
        assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), String(width));
        await page.screenshot({path:resolve('UnrealProject/Saved/GalleryTests/Cream-'+width+'.png'),fullPage:true});
    }
    await page.setViewportSize({width: 1440, height: 930});
    await page.goto(pathToFileURL(resolve('Reports/UI_review.html')).href+'#79');
    await page.waitForSelector('#current[src$="79_Equipment_Last.png"]');
    assert.equal((await readShot(page)).compare, true);
    await page.goto(pathToFileURL(resolve('Reports/UI_review.html')).href+'#11');
    await page.waitForSelector('img[src$="11_Career.png"]');
    assert.equal((await readShot(page)).path, '11_Career.png');
    assert.equal(await page.locator('#ratio').inputValue(), '100');
    await page.locator('#old').click();
    assert.equal(await page.locator('#ratio').inputValue(), '0');
    await page.locator('#new').click();
    assert.equal(await page.locator('#ratio').inputValue(), '100');
    await page.goto(pathToFileURL(resolve('Reports/UI_review.html')).href+'#43');
    await page.waitForSelector('img[src$="43_Title.png"]');
    assert.ok(await page.locator('#compare').isVisible());
    await page.goto(pathToFileURL(resolve('Reports/UI_review.html')).href+'#78');
    await page.waitForSelector('img[src$="78_Lesson_20.png"]');
    assert.equal((await readShot(page)).path, '78_Lesson_20.png');
    assert.ok(await page.locator('#compare').isHidden());
    for (const width of viewports) {
        await page.setViewportSize({width, height: 880});
        await groups.first().click();
        await readShot(page);
        await shots.first().focus();
        await page.keyboard.press('ArrowLeft');
        assert.ok((await readShot(page)).selected);
        assert.equal(await shots.last().getAttribute('aria-pressed'), 'true');
        await page.keyboard.press('ArrowRight');
        assert.ok((await readShot(page)).selected);
        assert.equal(await shots.first().getAttribute('aria-pressed'), 'true');
        assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), String(width));
    }
    await page.goto(pathToFileURL(resolve('Reports/progress_vi.html')).href);
    const metrics = JSON.parse(fs.readFileSync('Reports/roadmap_metrics.json','utf8'));
    for (const width of viewports) {
        await page.setViewportSize({width, height: 880});
        for (const button of await page.locator('[data-credit]').all()) {
            await button.click();
            const key = String(Number(await button.getAttribute('data-credit')));
            assert.equal(await page.locator('#pc').textContent(), Math.round(metrics.sensitivity_percent[key])+'%');
        }
        for (const [index, folder] of ['', 'BeforeSplit/', 'BeforeDiagonal/'].entries()) {
            await page.locator('[data-old="'+index+'"]').click();
            await page.locator('#shot').evaluate(img => img.decode());
            assert.equal(await page.locator('#shot').getAttribute('src'), 'VisualReview/'+folder+'43_Title.png');
        }
        await page.locator('details').evaluateAll(items => items.forEach(item => item.open=true));
        assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), 'progress '+width);
    }
    assert.deepEqual(errors, []);
    const result = {
        status: 'passed', images: photos.size, before: sliders, viewports, keyboard: true,
        progress: {versions: 3, weights: 3}, paths: [...photos]
    };
    fs.writeFileSync('Reports/ui_gallery_check.json', JSON.stringify(result, null, 2) + '\n');
    console.log('PASS', photos.size, 'links,', sliders, 'sliders and keyboard navigation at', viewports.length, 'sizes');
}

(async () => {
    const browser = await chromium.launch({executablePath: chrome, headless: true});
    try {
        await check(await browser.newPage({viewport: {width: 1440, height: 930}}));
    } finally {
        await browser.close();
    }
})().catch(error => { console.error(error); process.exitCode = 1; });
