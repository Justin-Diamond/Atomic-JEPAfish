function init(){
const $=id=>document.getElementById(id), ctx=$('screen').getContext('2d'), chess=new Chess(), icons=@@PIECES@@;
const wn=new Worker(URL.createObjectURL(new Blob([@@WORKER@@],{type:'text/javascript'})));
const gold='#ffb819',mint='#50d9cc',bg='#101110',ivory='#fff7e2';
let state='boot',prior='piece',view=true,chosen='e2',dest=0,last='',serial=0,manual=false,legal=[],sources=[],set=[],msg='',answer=null;
const san=m=>m.san.replace(/[#?!+]+$/g,''), number=s=>8*(s[1]-1)+s.charCodeAt(0)-97,
key=m=>(number(m.from)*64+number(m.to))*5+'qrbn'.indexOf(m.promotion||'q');
function refresh(from='e2',target='e4'){
 legal=chess.moves({verbose:true}).sort((a,b)=>key(a)-key(b));sources=[...new Set(legal.map(m=>m.from))];
 chosen=sources.includes(from)?from:sources[0];set=legal.filter(m=>m.from===chosen);dest=Math.max(0,set.findIndex(m=>m.to===target));
}
function line(str,y,size,color=ivory){ctx.fillStyle=color;ctx.textAlign='center';ctx.textBaseline='middle';ctx.font='bold '+size+'px monospace';ctx.fillText(str,64,y,124)}
function rect(x,y,w,h,color){ctx.fillStyle=color;ctx.fillRect(x,y,w,h)}
function panel(header,large,detail,prompt,secondary,accent=gold){
 line(header,10,9,accent);rect(10,20,108,1,'#494132');line(large,46,Math.min(38,Math.floor(197/Math.max(1,large.length))));line(detail,78,14,accent);line(prompt,102,9);line(secondary,117,8,'#bdbdb7')
}
function board(){
 const select=state==='piece'&&manual,target=state==='target',m=select?null:(target||state==='confirm')?set[dest]:chess.history({verbose:true}).at(-1);
 const src=select?chosen:m?.from;
 const options=select?sources:target?set.map(i=>i.to):[];
 for(let i=0;i<64;i++){
  const f=i%8,r=i>>3,s=String.fromCharCode(97+f)+(r+1),x=12+13*f,y=12+13*(7-r),pc=chess.get(s),opt=options.includes(s);
  if(!r){ctx.fillStyle='#cdc8bf';ctx.font='8px monospace';ctx.textAlign='center';ctx.fillText(s[0],x+6,122)}
  let fill=s===src?gold:s===m?.to?mint:(r+f)%2?'#edcaa6':'#92503b';
  rect(x,y,13,13,fill);
  if(opt&&s!==src&&s!==m?.to){rect(x,y,13,13,select?gold:mint);rect(x+1,y+1,11,11,fill)}
  if(!pc&&(opt||s===m?.to)){rect(x+5,y+5,3,3,s===m?.to?bg:mint)}
  if(!f){ctx.fillStyle='#cdc8bf';ctx.font='8px monospace';ctx.textAlign='left';ctx.fillText(r+1,3,y+8)}
  if(!pc)continue;
  const sprite=icons['pnbrqk'.indexOf(pc.type)],w=pc.color==='w';
  for(let p=0;p<2;p++)for(let a=0;a<10;a++)for(let b=0;b<9;b++)
    if(sprite[a]&(256>>b))rect(x+1+b+p,y+1+a+p,p?1:3,p?1:3,p===+w?ivory:bg);
 }
 const banner=select?'Piece '+chosen+' '+(sources.indexOf(chosen)+1)+'/'+sources.length:
  state==='end'?over():state==='thinking'?'Thinking…':state==='confirm'?'Confirm '+m.san+'?':
  target?m.from+'-'+m.to+'  '+m.san:m?'…'+m.san+' · '+(chess.inCheck()?'Check':'Your move'):'White to move';
 line(banner,6,8,gold)
}
function over(){return chess.isCheckmate()?(chess.turn()==='w'?'JEPAfish wins':'You win'):chess.isStalemate()?'Stalemate':'Draw'}
const speech=globalThis.SpeechRecognition||globalThis.webkitSpeechRecognition;
let listening=null,heard='',queuedUndo=false,nativeSize=false;
$('zoom').onclick=()=>{
 nativeSize=!nativeSize;
 $('zoom').setAttribute('aria-pressed',String(nativeSize));
 $('zoom').textContent='128 × 128 · '+(nativeSize?'Zoom in':'Zoom out');
 $('lcd').classList.toggle('native',nativeSize)
};
const names={p:'Pawn',r:'Rook',n:'Knight',b:'Bishop',q:'Queen',k:'King'};
const symbol={p:'♙',r:'♖',n:'♘',b:'♗',q:'♕',k:'♔'};
function stopListening(){
 const r=listening;listening=null;
 if(r)r.abort();
}
function mode(value){
 view=value;msg='';render()
}
function choose(square){
 if(state==='reply'){state='piece';manual=false}
 if(!['piece','target'].includes(state))return;
 stopListening();msg='';heard='';
 if(state==='target'&&set.some(m=>m.to===square)){
  const n=set.findIndex(m=>m.to===square);
  if(set[n].promotion){msg='Choose a promotion piece below or tilt to change it.';dest=n}
  else {dest=n;state='confirm'}
 }else if(sources.includes(square)){
  refresh(square,square[0]+'4');state='target';manual=true
 }else msg=state==='piece'?'Select a white piece with a legal move.':'Choose a highlighted destination or another white piece.';
 render()
}
function choices(){
 const box=$('choices');
 const pieces=state==='piece';
 const choices=pieces?sources:state==='target'?set:[];
 box.hidden=!choices.length;box.style.display=choices.length?'grid':'none';
 box.replaceChildren();
 for(const [i,item] of choices.entries()){
  const b=document.createElement('button'),sq=pieces?item:item.to;
  const pc=pieces?chess.get(sq).type:item.promotion;
  const label=pieces?names[pc]+' '+sq:'Review '+item.san;
  if(pc){const icon=document.createElement('span');icon.textContent=symbol[pc];b.append(icon)}
  b.append(pieces?sq:item.san);
  b.setAttribute('aria-label',label);b.title=label;
  b.setAttribute('aria-pressed',String(pieces?manual&&sq===chosen:i===dest));
  b.onclick=()=>{if(pieces)choose(sq);else{stopListening();dest=i;state='confirm';msg='';render()}};
  box.append(b);
 }
}
function speak(){
 if(listening){stopListening();msg='';render();return}
 if(!speech)return;
 const r=new speech();listening=r;heard='';msg='';r.lang='en-US';r.continuous=false;r.interimResults=false;
 r.onresult=e=>{
  if(listening!==r)return;
  const text=e.results[0][0].transcript.trim();
  listening=null;heard=text;$('phrase').value=text;
  proposal(text,true);
 };
 r.onerror=e=>{
  if(listening!==r)return;
  listening=null;
  msg=({'not-allowed':'Allow microphone access in site settings or type a move.',
   'audio-capture':'No microphone found. Try typing the move.',
   'network':'Speech service unavailable. Type a move or use the board.',
   'no-speech':'No speech detected. Tap Speak to try again.'})[e.error]||'Voice input unavailable. Type a move or select a piece.';
  render()
 };
 r.onend=()=>{if(listening===r){listening=null;msg='No move heard. Try again or type below.';render()}};
 try{r.start()}catch{listening=null;msg='Could not start speech. Use typed commands instead.'}
 render()
}
function render(){
 const m=set[dest],h=chess.history(),b=chess.history({verbose:true}).at(-1);
 const coord=q=>q.from+' - '+q.to+(q.promotion||'');
 rect(0,0,128,128,bg);
 if(state==='boot'){panel('JEPAfish','Atom','Loading','','');return}
 if(state==='error'){panel('JEPAfish','Error','Restart','Reload the page','');$('title').textContent='Engine stopped';$('status').textContent=msg;$('device').textContent='Offline';return}
 let t,p,button;
 const selecting=state==='piece'||state==='target',modal=['new','undo'].includes(state);
 if(state==='piece'){
  t=manual?'Choose a piece':'Your move';
  p=manual?'Tilt to cycle through movable pieces. Press to choose a destination.':'Pick a piece below or tap it on the board. You can also say a move and review it before playing.';
  button=manual?'Select '+chosen:'Choose a piece';
  if(manual)panel('SELECT PIECE',chosen,names[m.piece],'Tilt to change','Press to select');
  else panel(last?'Last: …'+last:'JEPAfish',chess.inCheck()?'Check':'White','Your move','Tap to speak','Tilt for pieces')
 }else if(state==='target'){
  t=names[m.piece]+' on '+chosen;p='Pick a legal destination to review your move. Tilt to cycle through the choices.';button='Review '+m.san;
  panel('DESTINATION',m.san,coord(m),'Tilt to change','Press to review')
 }else if(state==='confirm'){
  t='Confirm '+m.san+'?';p=names[m.piece]+' from '+m.from+' to '+m.to+(m.promotion?', promoting to '+names[m.promotion].toLowerCase():'')+'. Press to play or cancel to change your move.';button='Confirm '+m.san;panel('YOUR MOVE?',m.san,coord(m),'Tap to confirm','Hold to cancel')
 }else if(state==='thinking'){
  t='JEPAfish is thinking';p='You played '+b.san+'. The engine is searching legal replies.';button='Thinking…';panel('YOUR MOVE',b.san,coord(b),'JEPAfish thinking','')
 }else if(state==='reply'){
  t='JEPAfish played '+b.san;p='Move the black '+names[b.piece].toLowerCase()+' from '+b.from+' to '+b.to+'. Continue or enter your next move directly.';button='Continue';panel('JEPAfish',b.san,coord(b),chess.inCheck()?'Check! Tap to play':'Tap for next move','Hold for undo',mint)
 }else if(state==='end'){
  t=over();p='The last move was '+b.san+'.';button='New game';panel(t,b.san,coord(b),'Tap for new game','Hold for undo',mint)
 }else{
  const undo=state==='undo';t=undo?'Take back a turn?':'Start a new game?';p=undo?'Undo your last move and any reply.':'The current move list will be cleared.';button=undo?'Confirm undo':'Confirm new game';panel('CONFIRM',undo?'Undo?':'New?',undo?'Last turn':'New game','Tap to confirm','Hold to cancel')
 }
 if(view&&!modal){rect(0,0,128,128,bg);board()}
 if(listening){rect(0,0,128,128,bg);panel('MICROPHONE','Speak','Listening…','Say one command','Tap to stop',mint)}
 $('device').textContent=listening?'Listening':state==='thinking'?'Searching':'Engine ready';
 $('title').textContent=t;$('status').textContent=p;
 $('major').textContent=button;
 $('major').disabled=$('press').disabled=state==='thinking'||!!listening;
 $('lcd').disabled=false;
 for(const k of ['prev','next'])$(k).disabled=!selecting||!!listening;
 $('phrase').disabled=$('check').disabled=modal||state==='thinking'||!!listening;
 $('back').disabled=state==='thinking'||state==='reply'||state==='end'||(state==='piece'&&!manual);
 $('back').textContent=state==='confirm'||modal?'Cancel':'Back';
 $('view').setAttribute('aria-pressed',String(view));$('notation').setAttribute('aria-pressed',String(!view));
 $('view').disabled=$('notation').disabled=modal;
 $('undo').disabled=!h.length||modal||state==='thinking';$('restart').disabled=modal||state==='thinking';
 $('moves').textContent=h.map((s,i)=>i%2?s:(i/2+1)+'. '+s).join(' ')||'You play White.';$('moves').scrollTop=$('moves').scrollHeight;
 $('mic').disabled=!speech||modal||state==='thinking';$('mic').classList.toggle('on',!!listening);
 $('miclabel').textContent=listening?'Listening… Tap to stop':speech?'Speak a move':'Voice unavailable in this browser';
 $('hint').classList.toggle('warn',!!msg);
 $('hint').textContent=(heard?'Heard “'+heard+'”. ':'')+(msg||(listening?'Say a move, “show board” or “notation mode”.':speech?'Try “E four”, “knight to F three”, “show board” or “notation mode”.':'Try Chrome for voice, or type “E four” or “knight to F three”.'));
 $('info').textContent=answer?'Depth '+answer.info.depth+' · '+answer.info.nodes.toLocaleString()+' nodes · '+(answer.memoryBytes/1048576).toFixed(2)+' MiB':'';
 choices()
}

function tilt(d){
 stopListening();heard='';
 if(state==='piece'){if(manual)refresh(sources[(sources.indexOf(chosen)+d+sources.length)%sources.length],'');manual=true}
 else if(state==='target')dest=(dest+d+set.length)%set.length;msg='';render()
}
function back(){stopListening();heard='';msg='';if(state==='confirm'){state='piece';manual=false}
 else if(state==='new'||state==='undo')state=prior;
 else if(state==='target')state='piece';else manual=false;render()}
function ask(a){if(state==='thinking'||state==='boot'||state==='error'||(a==='undo'&&!chess.history().length))return;
 stopListening();heard='';prior=state==='confirm'?'piece':state;state=a;msg='';render()}
function press(){
 if(listening||state==='thinking')return;msg='';heard='';
 if(state==='piece'){if(!manual)manual=true;else state='target'}
 else if(state==='target')state='confirm';
 else if(state==='confirm'){
  chess.move(set[dest]);answer=null;
  if(chess.isGameOver())state='end';else{state='thinking';wn.postMessage({type:'go',id:++serial,moves:chess.history({verbose:true}).map(m=>m.lan),nodes:8000})}
 }else if(state==='reply'){manual=false;state='piece'}
 else if(state==='end')ask('new');
 else if(state==='new'||state==='undo'){
  if(state==='new')chess.reset();else{if(chess.turn()==='w')chess.undo();chess.undo()}
  last=chess.history().at(-1)||'';answer=null;state='piece';manual=false;refresh()
 }
 render()
}
function proposal(s,voice=false){
 if(!voice)heard='';
 s=s.trim().replace(/[.,!?]+$/g,'').replace(/\b(alpha|alfa|bravo|charlie|delta|echo|foxtrot|golf|hotel)\b/gi,w=>w[0].toLowerCase());
 const cmd=s.toLowerCase().replace(/^(?:switch to |show |open |go to )?(?:the )?/,'').replace(/ (mode|view)$/,'');
 if(['board','chessboard','chess board','notation','moves','toggle','switch'].includes(cmd)){
  $('phrase').value='';mode(['toggle','switch'].includes(cmd)?!view:!['notation','moves'].includes(cmd));return
 }
 if(cmd==='cancel'){back();$('phrase').value='';return}
 if(cmd==='new game'){ask('new');$('phrase').value='';return}
 if(!['piece','target','reply'].includes(state)){msg='Use the controls to confirm or cancel first.';render();return}
 s=s.replace(/\b(queen|king)['’]?s\s*side\b/gi,'$1 side');
 if(voice)s=s.replace(/\b(bee|be|see|sea|dee|ee|eff|gee|aitch)\b/gi,w=>({bee:'b',be:'b',see:'c',sea:'c',dee:'d',ee:'e',eff:'f',gee:'g',aitch:'h'}[w.toLowerCase()])).replace(/\bfor\b/gi,'four').replace(/\bate\b/gi,'eight');

 s=s.replace(/\b(?:king|queen)side\b/gi,w=>w.slice(0,-4)+' side');
 const lower=s.trim().toLowerCase().replace(/[+#?!]/g,'');
 if(lower==='undo'){$('phrase').value='';if(chess.history().length)ask('undo');else{msg='There is no move to undo.';render()}return}
 let a=lower.replace(/zero/g,'0').replace(/\b(one|two|three|four|five|six|seven|eight)\b/g,w=>' one two three four five six seven eight'.split(' ').indexOf(w)).replace(/\b(king|queen|rook|bishop|knight|night|pawn)\b/g,w=>({king:'k',queen:'q',rook:'r',bishop:'b',knight:'n',night:'n',pawn:''}[w])).replace(/\b(to|from|promote|promotes)\b/g,'').replace(/\b(takes|captures)\b/g,'x').replace(/\s/g,'');
 let cand=[];
 if(/^(castle|castle(k(side)?|short|long|q(side)?)|o-o(-o)?|0-0(-0)?)$/.test(a)){
  cand=legal.filter(m=>san(m).startsWith('O-O')&&(a==='castle'||(san(m)==='O-O-O')===/long|q|^.-.-.$/.test(a)))
 }else{
  const coord=a.replace(/[-=]/g,'');
  const isBishop=/^bishop/i.test(s.trim())||(!voice&&/^B(?=[a-hx])/.test(s.trim()));
  cand=legal.filter(m=>{
    if((m.lan===coord||m.piece+m.lan===coord)&&(!isBishop||m.piece==='b'))return true;
    if(isBishop&&m.piece!=='b')return false;
    if(!isBishop&&/^b[1-8x]/.test(a)&&m.piece!=='p')return false;
    const q=m.piece==='p'?'':m.piece;
    if(a.includes('x')&&!m.isCapture()&&!m.isEnPassant())return false;
    if(san(m).toLowerCase().replace(/=/g,'')===coord)return true;
    return [q,q+m.from[0],q+m.from[1],q+m.from].some(prefix=>((!q&&prefix&&!a.includes('x'))?false:prefix+m.to+(m.promotion||'')===coord.replace('x','')))
  })
 }
 if(cand.length!==1){msg=cand.length?'More than one move matches. Include the source square or castling side.':'No matching legal move. Check the square or enter coordinates.';render();return}
 const m=cand[0];refresh(m.from,m.to);dest=set.findIndex(a=>a.lan===m.lan);manual=false;state='confirm';msg='';$('phrase').value='';render();$('major').focus()
}
$('proposal').onsubmit=e=>{e.preventDefault();if(!$('check').disabled)proposal($('phrase').value)};
$('major').onclick=press;
$('press').onclick=()=>{if(!view&&state==='piece'&&!manual&&speech)speak();else press()};
$('mic').onclick=speak;$('prev').onclick=()=>tilt(-1);$('next').onclick=()=>tilt(1);$('view').onclick=()=>{stopListening();mode(true)};$('notation').onclick=()=>{stopListening();mode(false)};
$('back').onclick=back;$('undo').onclick=()=>ask('undo');$('restart').onclick=()=>ask('new');
let timer,held=false;
$('lcd').onpointerdown=()=>{held=false;timer=setTimeout(()=>{held=true;if(listening){stopListening();render()}else if(state==='thinking')queuedUndo=true;else if(['confirm','undo','new'].includes(state))back();else if(chess.history().length)ask('undo');else back()},800)};
for(const ev of ['pointerup','pointercancel','pointerleave'])$('lcd').addEventListener(ev,()=>clearTimeout(timer));
$('lcd').oncontextmenu=e=>e.preventDefault();
$('lcd').onclick=e=>{
 if(held||(e.detail>1&&state==='confirm')){held=false;return}
 if(listening){stopListening();render();return}
 if(view&&e.detail&&['piece','target','reply'].includes(state)){
  const r=$('screen').getBoundingClientRect();
  const f=Math.floor(((e.clientX-r.left)*128/r.width-12)/13);
  const row=Math.floor(((e.clientY-r.top)*128/r.height-12)/13);
  if(f>=0&&f<8&&row>=0&&row<8){choose('abcdefgh'[f]+(8-row));return}
 }
 $('press').click()
};
document.addEventListener('keydown',e=>{
 if(e.target=== $('phrase')||e.altKey||e.ctrlKey||e.metaKey||state==='boot')return;
 if(e.target?.tagName==='BUTTON'&&['Enter',' '].includes(e.key)&&!['prev','next','press','lcd'].includes(e.target.id))return;
 if(e.key==='ArrowDown'){e.preventDefault();if(!e.repeat)$(view?'notation':'view').click();return}
 if(e.key==='Escape'&&listening){stopListening();render();return}
 const id={ArrowLeft:'prev',ArrowRight:'next',ArrowUp:'back',ArrowDown:'view',Escape:'back',Enter:'major',' ':'major'}[e.key];
 if(id){e.preventDefault();if(!e.repeat||id==='prev'||id==='next')$(id).click()}
});
function failure(text){state='error';msg=text;render()}
wn.onerror=e=>failure(e.message);
wn.onmessage=e=>{const d=e.data;if(d.type==='ready'){state='piece';refresh();render()}
 else if(d.type==='error')failure(d.message);
 else if(d.type==='bestmove'&&state==='thinking'&&d.id===serial){
  if(d.hashBytes!==4194304||d.memoryBytes>8388608){failure('Unexpected memory configuration');return}
  try{last=chess.move(d.move).san;answer=d;state=chess.isGameOver()?'end':'reply';manual=false;refresh('','');if(queuedUndo){queuedUndo=false;ask('undo')}else render()}catch(err){failure(err.message)}
 }};
render()
}
init();
