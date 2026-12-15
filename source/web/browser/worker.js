'use strict'
importScripts('game.js?v=10')
let engine, db, profile, previous, pending=0, page=10, due, stopped=false
const held=new Set(), pulses=new Set(), events=[]
const keys={up:1,w:1,front:4096,down:2,s:2,back:8192,left:4,a:4,right:8,d:8,
 enter:16,'menu-back':32,escape:32,p:64,space:64,z:256,q:256,x:512,e:512,r:0}
const drive=new Set('left right up down w a s d z x q e front back'.split(' '))
const saveDir='/game/SAVES/'
const mutable=/^(PROFILE[01]\.VIT|TRACK[0-3]\.(VIT|BAK))$/
function fail(error){
 if(stopped)return
 stopped=true
 postMessage({type:'error',message:error?.message||'Could not read game data.'})
}
function request(req){
 return new Promise((resolve,reject)=>{
  req.onsuccess=()=>resolve(req.result)
  req.onerror=()=>reject(req.error)
 })
}
function snapshot(){
 const files={}
 for(const name of engine.FS.readdir(saveDir)){
  if(mutable.test(name))files[name]=engine.FS.readFile(saveDir+name)
 }
 return files
}
function persist(){
 const now=snapshot()
 if(Object.keys(now).length===Object.keys(previous).length &&
   Object.keys(now).every(k=>now[k].length===previous[k]?.length &&
    now[k].every((v,i)=>previous[k][i]===v)))return
 const tx=db.transaction('saves','readwrite')
 tx.onabort=()=>fail(new Error('Browser storage could not save your progress.'))
 tx.objectStore('saves').put(now,profile)
 previous=now
}
// WORKERFS reads synchronously. Retain only two chunks of the current movie.
const blocks=new Map()
const blockSize=4194304
// A hosted chunk is either raw or a shorter LZ4 block.
function unpack(input,size){
 const src=new Uint8Array(input),dst=new Uint8Array(size)
 let i=0,j=0
 function length(n){
  if(n===15){
   let b
   do{
    if(i>=src.length)throw Error('Incomplete length')
    b=src[i++];n+=b
   }while(b===255)
  }
  return n
 }
 while(i<src.length){
  const token=src[i++],n=length(token>>4)
  if(i+n>src.length || j+n>size)throw Error('Invalid literals')
  dst.set(src.subarray(i,i+n),j);i+=n;j+=n
  if(i===src.length)break
  if(i+2>src.length)throw Error('Missing distance')
  const distance=src[i++]|src[i++]<<8
  const end=j+length(token&15)+4
  if(!distance || distance>j || end>size)throw Error('Invalid video match')
  while(j<end){dst[j]=dst[j-distance];j++}
 }
 if(j!==size)throw Error('Incomplete video')
 return dst
}
function block(url,index,size){
 const split=url.startsWith('media/')
 const key=split?url+'-'+index:url
 if(!blocks.has(key)){
  const req=new XMLHttpRequest()
  req.open('GET',key,false)
  req.responseType=split?'arraybuffer':'blob'
  req.send()
  const expected=split?Math.min(blockSize,size-index*blockSize):size
  if(req.status!==200)throw Error('Missing track video')
  let data=req.response
  if(split)data=new Blob([data.byteLength<expected?unpack(data,expected):data])
  if(data.size!==expected)
   throw Error('Unable to load track video. Retry the race.')
  if(!split)blocks.clear()
  if(blocks.size===2)blocks.delete(blocks.keys().next().value)
  blocks.set(key,data)
 }
 return blocks.get(key)
}
function videoFile({url,size}){
 return {size,slice(start,end){
  if(!url.startsWith('media/'))return block(url,0,size).slice(start,end)
  const parts=[]
  end=Math.min(size,end)
  while(start<end){
   const index=Math.floor(start/blockSize)
   const base=index*blockSize
   parts.push(block(url,index,size).slice(start-base,end-base))
   start=base+blockSize
  }
  return parts.length===1?parts[0]:new Blob(parts)
 }}
}
async function mount(files){
 const assets={DATA:[],MENUDATA:[]}, saves=[]
 let folder
 for(const {file,path,video} of files){
  const [base,dir,...parts]=path.split('/')
  if(!dir||!parts.length||parts.some(n=>!n||n==='.'||n==='..'))continue
  folder=base
  const name=parts.join('/')
  if(dir==='SAVES' && parts.length===1 && file.size<65536 &&
      (mutable.test(name)||/^(ONOFF|TIMES|WHEEL|CONFIG|TRACK[0-3])\.DAT$/.test(name)))saves.push([name,file])
  else if(dir==='DATA'||dir==='MENUDATA')assets[dir].push({name,data:video?videoFile(video):file})
 }
 if(!assets.DATA.length||!assets.MENUDATA.length||!saves.length)
  throw new Error('Incomplete game data on server.')
 const fs=engine.FS
 fs.mkdir('/game')
 for(const dir of ['DATA','MENUDATA']){
  const path='/game/'+dir
  fs.mkdir(path)
  fs.mount(engine.WORKERFS,{blobs:assets[dir]},path)
 }
 fs.mkdir('/game/SAVES')
 for(const [name,file] of saves)fs.writeFile(saveDir+name,new Uint8Array(await file.arrayBuffer()))
 // Keep the assets read-only. Only journaled profile and editor records persist.
 profile='stunt-en/'+folder
 const open=indexedDB.open('stunt-local',1)
 open.onupgradeneeded=()=>open.result.createObjectStore('saves')
 db=await request(open)
 const stored=await request(db.transaction('saves').objectStore('saves').get(profile))
 if(stored)for(const [name,data] of Object.entries(stored)){
  if(mutable.test(name))fs.writeFile(saveDir+name,data)
 }
 previous=snapshot()
}
let hz=30
function tick(){
 if(stopped)return
 try{
  if(pending<3 && (page!==7||events.length)){
   const [key,x,y]=events.shift()||['',-1,-1]
   let pressed=keys[key]||0, mask=0
   if(page===5 && key==='z')pressed=1024
   if(page===2 && key==='x')pressed=2048
   if(page===6 && key==='enter')pressed=0
   for(const k of held)mask|=keys[k]
   for(const k of pulses)mask|=keys[k]
   pulses.clear()
   const state=engine._web_tick(mask|pressed,pressed,x,y,+(key==='r'))
   hz=(state & (1<<25)) ? 60 : 30
   const prior=page
   page=state&255
   if(prior!==page||prior===5)persist()
   const video=engine._web_rgba(), pcm=engine._web_audio()
   const rgba=engine.HEAPU8.slice(video,video+640*480*4).buffer
   const audio=engine.HEAPU8.slice(pcm,pcm+192000/hz).buffer
   pending++
   postMessage({type:'frame',page,flags:state>>>24,choice:(state>>>8)&255,course:(state>>>16)&255,rgba,audio},[rgba,audio])
  }
  due=Math.max(due+1000/hz,performance.now()-35)
  setTimeout(tick,Math.max(1,due-performance.now()))
 }catch(error){fail(error)}
}
async function boot(files){
 engine=await createStunt({locateFile:path=>path+"?v=10"})
 await mount(files)
 if(!engine._browser_open())
  throw new Error('Missing or incompatible data.')
 postMessage({type:'ready'})
 due=performance.now()
 tick()
}
onmessage=({data:k})=>{
 if(k?.files){boot(k.files).catch(fail);return}
 if(typeof k!=='string')return
 if(k==='ack')pending=Math.max(0,pending-1)
 else if(k==='blur'){
  held.clear(); pulses.clear(); events.length=0
  if(page===6)events.push(['p',-1,-1])
 }else if(k.startsWith('tap ')){
  const [,x,y]=k.split(' ').map(Number)
  if(x>=0&&x<640&&y>=0&&y<480)events.push(['',x,y])
 }else if(k.startsWith('-'))held.delete(k.slice(1))
 else if(Object.prototype.hasOwnProperty.call(keys,k)&&!held.has(k)){
  held.add(k)
  if(page===6&&drive.has(k))pulses.add(k)
  else events.push([k,-1,-1])
 }
}
