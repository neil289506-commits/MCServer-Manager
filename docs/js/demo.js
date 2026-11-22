
['儀表板','主控台','Properties','Mods','資源包','資料包','世界','玩家','封鎖名單','備份','效能'].forEach((t,i)=>{const s=document.createElement('span');s.className='mtab'+(i?'':' on');s.textContent=t;s.onclick=()=>{document.querySelectorAll('.mtab').forEach(x=>x.classList.remove('on'));s.classList.add('on')};mt.append(s)});
document.querySelectorAll('.srv').forEach(s=>s.onclick=()=>{document.querySelectorAll('.srv').forEach(x=>x.classList.remove('on'));s.classList.add('on');toast('已切換:'+s.dataset.n)});
let run=false,timer,cpu=[...Array(60)].fill(8),mem=[...Array(60)].fill(30);
const lines=['[Server thread/INFO]: Starting minecraft server version 1.21.1','[Server thread/INFO]: Loading Fabric mods (14)','[Server thread/INFO]: Preparing level "world"','[Server thread/INFO]: Done (3.412s)! For help, type "help"','[Server thread/INFO]: Steve joined the game','[Server thread/INFO]: <Steve> hello!','[Server thread/INFO]: Alex joined the game'];
let li=0;
function draw(){const c=ch.getContext('2d');c.clearRect(0,0,400,120);[[cpu,'#4d86e8'],[mem,'#a855f7']].forEach(([a,col])=>{c.beginPath();a.forEach((v,i)=>c[i?'lineTo':'moveTo'](i*400/59,120-v*1.1));c.strokeStyle=col;c.lineWidth=2;c.stroke();c.lineTo(400,120);c.lineTo(0,120);c.fillStyle=col+'22';c.fill()});c.fillStyle='#9ab';c.font='11px sans-serif';c.fillText('CPU / RAM',8,14)}
function tick(){cpu.push(run?30+Math.random()*50:5+Math.random()*6);mem.push(run?55+Math.random()*10:28+Math.random()*3);cpu.shift();mem.shift();draw()}
setInterval(tick,500);draw();
st.onclick=()=>{run=!run;st.textContent=run?'■ 停止':'▶ 啟動';state.textContent=run?'● 運行中':'● 已停止';state.style.color=run?'#34d399':'';
 clearInterval(timer);if(run){log.textContent='';li=0;timer=setInterval(()=>{if(li<lines.length)log.textContent+=lines[li++]+'\n';log.scrollTop=1e5},700)}else log.textContent+='[Server thread/INFO]: Stopping server\n'};
ip.onclick=()=>{toast('已複製 100.64.12.7:25565(Tailscale)')};
