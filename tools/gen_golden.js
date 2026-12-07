// JS 게임(ubiquitous-chainsaw, dist 를 8778 포트로 서빙)에서 골든 값을 뽑는다: NODE_PATH=$(npm root -g) node tools/gen_golden.js
// 동굴(지하)층과 자경단 캠프는 C++ 에 아직 없으므로 끈 상태(genCaves 무력화, noCamps)로 뽑는다.
const {chromium}=require('playwright');
(async()=>{const b=await chromium.launch({args:['--use-gl=swiftshader','--enable-unsafe-swiftshader']});const p=await b.newPage();
await p.goto('http://localhost:8778/index.html');await p.waitForFunction(()=>typeof newGame==='function');
const out=await p.evaluate(()=>{
 const fnv=(a)=>{let h=2166136261>>>0;for(const v of a){h^=v;h=Math.imul(h,16777619)>>>0;}return h>>>0;};
 const res=[];
 const rngT=[];{const r=mulberry(12345);for(let i=0;i<5;i++)rngT.push(r());const hs=hashStr('참호전');const hv=[hs(),hs(),hs()];const h2=hashStr('abc')();res.push('RNG mulberry12345 '+rngT.map(x=>x.toPrecision(17)).join(' '));res.push('RNG hash참호전 '+hv.join(' '));res.push('RNG hashabc '+h2);}
 genCaves=function(){};   // 지하(동굴)층은 C++ 에 아직 없다
 const TY=['tree','rock','house','shed','ruin','warehouse','apartment','fence'];
 for(const flat of [true,false])for(const seed of ['alpha','Z9','참호전','seed-0042'])for(const biome of ['plain','swamp','snow','arid'])for(const size of [64,96]){
  const g=newGame({seed,size,enemies:1,soldiers:24,biome,flat,noCamps:true,minDist:30});
  const cnt=[0,0,0,0,0];for(let i=0;i<g.N;i++)cnt[g.tt[i]]++;
  const obs=[];for(const o of g.obSet){if(o.natural===false)continue;obs.push([o.y,o.x,TY.indexOf(o.type)]);}
  obs.sort((a,b)=>a[0]-b[0]||a[1]-b[1]||a[2]-b[2]);
  const oh=fnv(obs.flat());
  res.push(['WORLD',seed,biome,size,flat?1:0,fnv(g.tt),fnv(g.dec),cnt.join(','),fnv(g.trench),fnv(g.road),fnv(g.up),fnv(g.brush),fnv(g.lv),fnv(g.sl),oh,obs.length,g.hill?1:0].join(' '));
 }
 return res.join('\n');});
require('fs').writeFileSync(__dirname+'/../tests/golden/terrain.txt',out+'\n');console.log(out.split('\n').slice(0,6).join('\n'));await b.close()})();
