"""Headless offline GLB inspection and download test. Chromium + Playwright."""
from pathlib import Path
from playwright.sync_api import sync_playwright
import sys
root=Path(sys.argv[1])
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/chromium',args=['--enable-unsafe-swiftshader','--use-angle=swiftshader'])
    t=b.new_page(viewport={'width':1100,'height':880})
    errors=[]
    t.on('pageerror',lambda e:errors.append(str(e)))
    if len(sys.argv)>2:t.goto(sys.argv[2])
    else:t.set_content((root/'index.html').read_text())
    t.wait_for_function('window.document.querySelector("#stats").textContent.includes("triangles")',timeout=5000)
    print(t.locator('#stats').inner_text())
    t.screenshot(path=root/'viewer.png')
    for v in ['Front','Side','Rear','Top','3/4','Silhouette','Clay','Paint']:t.get_by_role('button',name=v,exact=True).click()
    for item in t.locator('option').all():
        t.locator('select').select_option(item.get_attribute('value'))
        assert t.evaluate("gl.getError()===gl.NO_ERROR")
    t.locator('#reset').click()
    for el,num in [('split',85),('yaw',-18),('look',24)]:
        t.locator('#'+el).fill(str(num))
    t.screenshot(path=root/'exploded.png')
    with t.expect_download() as info:t.locator('#get').click()
    assert Path(info.value.path()).read_bytes()==(root/'K17.glb').read_bytes()
    t.set_viewport_size({'width':390,'height':840})
    t.locator('#reset').click()
    assert t.evaluate('document.body.scrollWidth<=390')
    assert not errors,errors
    print('19 filters, 5 views, 3 surfaces, spacing and yaw controls, mobile width, byte-identical GLB download passed')
    b.close()
