// Detect the usable screen geometry instead of guessing from a model string.
function setupLayout(resetInputs){
 const root=document.documentElement
 const picker=document.querySelector('#layout')
 const status=document.querySelector('#layoutStatus')
 const stacked=matchMedia('(vertical-viewport-segments: 2)')
 const book=matchMedia('(horizontal-viewport-segments: 2)')
 const bent=matchMedia('(device-posture: folded)')
 const coarse=matchMedia('(pointer: coarse)')
 const posture=navigator.devicePosture
 let last=''
 try{
  const saved=localStorage.getItem('stunt-layout')
  if(saved==='folded'||saved==='standard')picker.value=saved
 }catch{}
 function update(){
  const segments=Array.from(window.viewport?.segments||[]).sort((a,b)=>a.top-b.top)
  const [top,bottom]=segments
  const vertical=segments.length===2 && bottom.top>=top.bottom && top.height>0 && bottom.height>0
  const folded=picker.value==='folded'||(picker.value==='auto'&&
    (vertical||stacked.matches||bent.matches||posture?.type==='folded'||book.matches))
  const kind=folded?'folded':coarse.matches?'touch':'keyboard'
  const signature=[kind,innerWidth,innerHeight,vertical&&top.bottom,vertical&&bottom.top].join('/')
  if(signature===last)return
  last=signature
  resetInputs()
  root.dataset.layout=kind
  // CSS env() is also supported by browsers without the JS geometry API.
  for(const [name,value] of [['--screen-end',top?.bottom],['--deck-start',bottom?.top]]){
   if(vertical)root.style.setProperty(name,value+'px')
   else root.style.removeProperty(name)
  }
  status.textContent=folded?'Game above · controls below':coarse.matches?'Touch controls':'Keyboard and mouse'
 }
 function refresh(){requestAnimationFrame(update)}
 for(const media of [stacked,book,bent,coarse]){
  if(media.addEventListener)media.addEventListener('change',refresh)
  else media.addListener(refresh)
 }
 posture?.addEventListener('change',refresh)
 window.addEventListener('resize',refresh)
 window.addEventListener('pageshow',refresh)
 window.visualViewport?.addEventListener('resize',refresh)
 picker.onchange=()=>{
  try{localStorage.setItem('stunt-layout',picker.value)}catch{}
  update()
  picker.blur()
 }
 update()
}
