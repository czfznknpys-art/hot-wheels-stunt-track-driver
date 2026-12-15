const {chromium, firefox, webkit} = require('playwright')
const assert = require('node:assert/strict')

async function test(engine) {
  const browser = await engine.launch()
  try {
    const page = await browser.newPage({viewport:{width:860,height:820}})
    await page.route('**/assets.json',route=>route.fulfill({status:404}))
    await page.goto(process.argv[2] || 'http://127.0.0.1:8197/')
    await page.waitForSelector('#retry')
    await page.evaluate(() => {
      loader.hidden = true
      game.hidden = false
      game.append(layoutTools)
      setPage({page:6,flags:0})
    })
    assert.equal(await page.locator('input[type=file]').count(),0)
    const layout = value => page.waitForSelector('html[data-layout='+value+']',{timeout:3000})
    await layout('keyboard')
    await page.keyboard.down('w')
    await page.keyboard.down('ArrowLeft')
    assert.equal(await page.evaluate(()=>down.size),2)
    await page.evaluate(() => {
      Object.defineProperty(window,'viewport',{value:{segments:[
        {top:0,bottom:380,height:380},{top:402,bottom:820,height:418}
      ]}})
      dispatchEvent(new Event('resize'))
    })
    await layout('folded')
    assert.equal(await page.evaluate(()=>down.size),0)
    const screen = await page.locator('canvas').boundingBox()
    assert.ok(screen.y+screen.height<=380)
    for (const selector of ['.pad.left','.pad.right','header','#layout']) {
      const box = await page.locator(selector).boundingBox()
      assert.ok(box.y>=402 && box.y+box.height<=820,selector)
    }
    await page.evaluate(()=>setPage({page:0,flags:0}))
    assert.ok((await page.locator('#navigation').boundingBox()).y>=402)
    await page.selectOption('#layout','standard')
    await layout('keyboard')
    await page.selectOption('#layout','folded')
    await page.reload()
    await layout('folded')
    console.log(engine.name(),'passed')
  } finally {
    await browser.close()
  }
}
test(chromium).then(()=>test(firefox)).then(()=>test(webkit)).catch(error=>{
  console.error(error)
  process.exitCode=1
})
