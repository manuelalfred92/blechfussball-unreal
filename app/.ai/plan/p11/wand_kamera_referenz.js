const r=Math.PI/180,D=650,H=303.6,FOV=80.5,Aspect=16/9,CR=1152,FL=5120,FW=4096,FH=2048;
const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i]),mul=(a,s)=>a.map(v=>v*s),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),len=a=>Math.sqrt(dot(a,a)),norm=a=>{const l=len(a)||1;return mul(a,1/l)},cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const clamp=(x,a,b)=>Math.max(a,Math.min(b,x));
function Inside(p,M=20){const x=Math.abs(p[0]),y=Math.abs(p[1]);if(x>FL-M||y>FW-M||p[2]<M*.75||p[2]>FH-M)return false;const dx=x-(FL-CR),dy=y-(FW-CR);return!(dx>0&&dy>0&&Math.hypot(dx,dy)>CR-M)}
const VH=Math.atan(Math.tan(FOV/2*r)/Aspect),K=Math.atan(.8*Math.tan(VH));
function PosAt(f,d,U,e,l){return add(add(f,mul(d,-Math.cos(e)*l)),mul(U,Math.sin(e)*l))}
function MaxLen(f,d,u,e,max){if(Inside(PosAt(f,d,u,e,max)))return max;let lo=0,hi=max;for(let i=0;i<20;i++){const m=(lo+hi)/2;if(Inside(PosAt(f,d,u,e,m)))lo=m;else hi=m}return lo}
function Compute(c,b,U){U=norm(U);const tb=sub(b,c),plane=sub(tb,mul(U,dot(tb,U))),hd=len(plane);const d=hd>1?norm(plane):[1,0,0];const f=add(c,mul(U,20)),base=Math.atan2(H,D),L=Math.hypot(D,H),be=Math.atan2(dot(sub(b,f),U),Math.max(200,hd));const e0=clamp(base-.6*Math.max(0,be),-5*r,base);const LenAt=e=>MaxLen(f,d,U,e,L);let e=e0,l=LenAt(e);
 if(l<300){let be2=e,bl=l;for(let q=e;q<=48*r+1e-6;q+=r){const k=LenAt(q);if(k>bl){bl=k;be2=q}if(k>=300)break}e=be2;l=bl;
  if(l<200){for(let q=48*r;q<=89*r+1e-6;q+=r){const k=LenAt(q);if(k>l){l=k;e=q}if(k>=200)break}}
  if(l<200){for(let q=e0;q>=-89*r-1e-6;q-=r){const k=LenAt(q);if(k>l){l=k;e=q}if(k>=200)break}}
  if(l<1)l=200;}
 const p=PosAt(f,d,U,e,l),toF=norm(sub(f,p)),want=norm(sub(b,p));const ang=Math.acos(clamp(dot(want,toF),-1,1));let look=want;
 if(ang>K){const t=(ang-K)/ang;const s=Math.sin(ang)||1;look=norm(add(mul(want,Math.sin(ang*(1-t))/s),mul(toF,Math.sin(ang*t)/s)))}
 const toCar=norm(sub(c,p)),carAng=Math.acos(clamp(dot(look,toCar),-1,1))/r,ballAng=Math.acos(clamp(dot(look,want),-1,1))/r;
 return{p,l,e:e/r,inside:Inside(p),carAng,ballAng,carBehind:dot(sub(c,p),look)<0,look,U,d}}
for(const[n,c,U]of[['Wand Y4079 Z623',[0,4079,623.7],[0,-1,0]],['Wand hoch Z1500',[0,4079,1500],[0,-1,0]],['Decke Z2007',[0,0,2007],[0,0,-1]],['Boden',[0,0,40.7],[0,0,1]],['Boden nahe Wand',[0,3940,40.7],[0,0,1]]])for(const[bn,b]of[['Mitte',[0,0,93]],['hoch',[1500,0,1500]],['nah vor Auto',[0,3500,93]]]){const o=Compute(c,b,U);console.log(`${n}, Ball ${bn}: innen=${o.inside?'ja':'NEIN'} Abstand=${o.l.toFixed(0)} e=${o.e.toFixed(0)} AutoWinkel=${o.carAng.toFixed(1)}° BallWinkel=${o.ballAng.toFixed(1)}° Auto hinter Kamera=${o.carBehind}`)}