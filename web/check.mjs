// Run from the project root. This test needs no browser or network access.
import {readFileSync as read} from 'node:fs'
import {resolve,join} from 'node:path'
import {strict as assert} from 'node:assert'
import {inflateSync} from 'node:zlib'
const root=resolve(process.argv[2]||'site/dist')
const wasm=read(join(root,'lib/trail.wasm'))
const alignment=JSON.parse(read(join(root,'lib/runtime.js'),'utf8').match(/const alignment=(\[.*\]);/)[1].replace(/([,\[])(-?)\./g,'$1$20.'))
const io={fd_close:()=>8,fd_seek:()=>8,fd_write:()=>8}
const w=(await WebAssembly.instantiate(wasm,{wasi_snapshot_preview1:io})).instance.exports
w._initialize()
for(let i=0;i<6;i++){
 const raw=inflateSync(read(join(root,'models/'+i+'.ptm')).subarray(4))
 let a=w.reserve(i,raw.length)
 new Uint8Array(w.memory.buffer,a,raw.length).set(raw)
 assert.equal(w.install(i),1)
 let minX=1000,minY=1000,top=-1,right=-1,hit=0,shown=0
 const [l,y,k]=alignment[i],size=680*k
 const t0=performance.now()
 for(let j=0;j<160;j++){
   const state=(j==31||j==88?1:0)|(j>=31&&j<63?2:0)|(j>=94&&j<115&&j%3==1?4:0)|(j==122?8:0)
   w.showcase(i,size,.045,Math.cos(j*.08),Math.sin(j*.09),state)
   const f=new Float32Array(w.memory.buffer,w.commands(),w.commandCount()*10),ints=new Int32Array(w.memory.buffer,w.commands(),w.commandCount()*10)
   const src=Array.from(f.slice(4,8))
   assert.equal(ints[0],6)
   const x0=384-l*size+src[0],y0=680*.459-y*size+src[1]
   const x1=x0+src[2],y1=y0+src[3]
   minX=Math.min(minX,x0);minY=Math.min(minY,y0);right=Math.max(right,x1);top=Math.max(top,y1)
   let width=w.imageWidth(),height=w.imageHeight()
   let pos=w.sprite()
   assert.ok(width*height>=1000)
   if(j==44||j==100||x0<0||y0<1||x1>=768||y1>=680){
    const pixel=new Uint8Array(w.memory.buffer,pos,width*height*4)
    let count=0,cut=0
    for(let p=0;p<width*height;p++)if(pixel[p*4+3]>60){
     count++
     let x=x0+p%width*src[2]/width,y=y0+Math.floor(p/width)*src[3]/height
     if(x<0||x>=768||y<0||y>=680)cut++
    }
    assert.equal(cut,0,'Model clipped: species '+i+' sample '+j)
    assert.ok(count>5000);shown+=count
   }
   hit+=w.commandCount()>1
 }
 let cost=Math.round((performance.now()-t0)/1.6)/100
 assert.ok(shown);if(!i)assert.ok(hit>8)
 assert.ok(minX>=0&&minY>=0&&right<=768&&top<=680,'Projection outside the canvas')
 let spins=0
 for(let rate of [30,60,120]){
   for(let width of [310,720]){
    let n=62,mid=width/2,cy=165.6
    const spacing=width===310?24:0
    w.selectPet(i,mid-.73*n,cy,n,spacing)
    let dizzy=false,stagger=false,down=false
    for(let j=0;j<rate*7.25;j++){
      const theta=Math.PI+Math.PI*2*Math.min(5.04,j/rate/.52)
      w.followPet(mid+Math.cos(theta)*n*.73,cy+Math.sin(theta)*n*.73,1/rate,width,360,7,0,n,56,1.0,spacing)
      const bits=w.status()
      if(bits&32){assert.ok(j/rate/.52>=4.999,'Dizzy before five laps');dizzy=true}
      if(bits&256)stagger=true
      if(bits&512){assert.ok(stagger);down=true}
    }
    assert.equal(w.status()&32,0,'Did not recover')
    spins+=dizzy&&stagger&&down
   }
 }
 console.log('species',i,'hero bounds',[minX,minY,right,top].map(Math.round),'ms',cost,'spin',spins,'/ 6')
 assert.equal(spins,6)
}
console.log('PASS all six species, showcase and 36 spin trials')
