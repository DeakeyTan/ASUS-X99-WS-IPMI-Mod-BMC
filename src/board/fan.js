/* X99-WS/IPMI sensor panel. Only one explicitly selected, identified RPM sensor.
   Keep the firmware CSRFTOKEN, session and permission processing via xmit. */
;(function(){
'use strict'
const byId=x=>document.getElementById('_'+x)
const uint=v=>(typeof v==='number'||typeof v==='string'&&/^\d+$/.test(v))&&Number.isSafeInteger(+v)&&+v>=0
const eq=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i])
const admin=()=>!!top.user?.isAdmin?.()&&!top.gFlashMode&&!parent.oMenu?.rcLocked
const names=['LowNRThresh','LowCTThresh','LowNCThresh','HighNCThresh','HighCTThresh','HighNRThresh']
const map={CPU_FAN1:160,CPU_FAN2:161,FRNT_FAN1:162,FRNT_FAN2:163,FRNT_FAN3:164,FRNT_FAN4:165,REAR_FAN1:166,FRNT_FAN5:168,FRNT_FAN6:169,FRNT_FAN7:170}
const fan=r=>r&&+r.SensorType===4&&+r.SensorUnit2===18
const limits=r=>names.map(k=>r[k]/1000)
function eligible(r,rows){
 if(!fan(r)||!admin()||!uint(r.SensorNumber)||map[r.SensorName]!==+r.SensorNumber||
  !uint(r.OwnerLUN)||+r.OwnerLUN!==0||(r.OwnerID!==undefined&&(!uint(r.OwnerID)||+r.OwnerID!==32))||
  !uint(r.SensorAccessibleFlags)||+r.SensorAccessibleFlags!==0||!uint(r.SensorState)||r.SensorState<1||r.SensorState>255||(+r.SensorState&32)||
  !uint(r.SensorReading)||r.SensorReading<=0||r.SensorReading>25500000||r.SensorReading===255000||
  !uint(r.SettableReadableFlags)||(+r.SettableReadableFlags&0x073f)!==0x073f)return false
 if(rows.filter(x=>x&&(x.SensorName===r.SensorName||+x.SensorNumber===+r.SensorNumber&&+x.OwnerLUN===+r.OwnerLUN)).length!==1)return false
 const vals=limits(r)
 return names.every((k,i)=>uint(r[k])&&r[k]%100000===0&&vals[i]<=25500&&(!i||vals[i]>=vals[i-1]))&&vals[3]>0
}
const add=(p,tag,text,cls)=>{const x=document.createElement(tag);if(cls)x.className=cls;if(text!==undefined)x.textContent=text;p.append(x);return x}
function request(fields){
 return new Promise((ok,fail)=>{
  const timer=setTimeout(()=>fail(Error('Request timed out')),16000)
  const end=(a)=>{
   clearTimeout(timer)
   if(!a||a.status!==200||a.timeout||a.HAPI_STATUS!==0)return fail(Error('BMC rejected the request or the session ended.'))
   if(fields){if(!/WEBVAR_JSONVAR_SETTHRESHOLD\s*=/.test(a.data||''))return fail(Error('Unexpected response.'));return ok(true)}
   const arr=window.WEBVAR_JSONVAR_HL_GETALLSENSORS?.WEBVAR_STRUCTNAME_HL_GETALLSENSORS
   if(!Array.isArray(arr)||arr===old||!/WEBVAR_JSONVAR_HL_GETALLSENSORS\s*=/.test(a.data||''))return fail(Error('No fresh readings.'))
   ok(arr)
  }
  const old=window.WEBVAR_JSONVAR_HL_GETALLSENSORS?.WEBVAR_STRUCTNAME_HL_GETALLSENSORS
  const opt={url:'/rpc/'+(fields?'setthreshold':'getallsensors')+'.asp',timeout:14,status:'',show_progress:false,onrcv:end,ontimeout:()=>end(null)}
  if(!fields){xmit.get(opt);return}
  const tx=new xmit.getset(opt)
  for(const key of Object.keys(fields))tx.add(key,String(fields[key]))
  tx.send()
 })
}
let current=null,busy=false,box
const previous=new Map()
function setup(r){
 if(!box){
  const target=document.querySelector('#_infoRight .uLimits')||byId('lowerNC')?.closest('ul')
  if(!target)return
  box=document.createElement('section');box.id='fan5';target.after(box)
 }
 const old=byId('btnThresholdSettings')
 if(old){old.hidden=!!fan(r);if(fan(r))old.disabled=true}
 current=r
 if(busy)return
 box.replaceChildren();box.hidden=!fan(r)
 if(box.hidden)return
 const h=add(box,'header',undefined,'f5head')
 add(h,'strong','Fan thresholds');add(h,'small',r.SensorName)
 if(!eligible(r,SENSORINFO_DATA)){
  add(box,'p',admin()?'Read only. Check availability, sensor ID and writable limits.':'Read only. Administrator access required.')
  return
 }
 const initial=limits(r),before=initial.slice(0,3)
 const rpm=r.SensorReading/1000,state=byId('sensorState')?.textContent.trim()||'Unknown'
 const alarm=(Number(r.SensorState)&222)!==0
 const status=add(box,'p','BMC state · '+state+'\nCurrent reading · '+rpm+' RPM\nApplied limits · '+before.join(' / ')+' RPM','f6status')
 status.dataset.warn=String(alarm)
 if(alarm)add(box,'p','The controller still reports an alert. Readings can recover before the status clears. Check subsequent readings and the event log.','f6note')
 const help=add(box,'details')
 add(help,'summary','How lower limits work')
 add(help,'p','Non-recoverable is the lowest threshold. Critical and Warning can be equal. Use 100 RPM increments. Recovery may depend on hysteresis and controller sampling. These limits do not control fan speed.')
 const note=add(box,'p','Draft only. Presets do not write until you choose Apply and confirm.')
 const grid=add(box,'div',undefined,'f5grid')
 const inputs=['Non-recoverable','Critical','Warning'].map((v,i)=>{
  const l=add(grid,'label',v);const n=add(l,'input')
  n.type='number';n.min=100;n.max=initial[3];n.step=100;n.value=before[i];n.inputMode='numeric';n.oninput=update
  const err=add(l,'span','','f6err');err.id='lower-error-'+i;err.hidden=true
  n.required=true;n.max=initial[3]-100;n.setAttribute('aria-label',v+' RPM');n.setAttribute('aria-describedby',err.id)
  return n
 })
 const meter=add(box,'div',undefined,'f5meter');meter.setAttribute('aria-hidden','true')
 const bar=add(meter,'i'),mark=add(meter,'b')
 const preview=add(box,'p');preview.setAttribute('aria-live','polite')
 const row=add(box,'div',undefined,'f5row')
 function button(label,fn){
  const btn=add(row,'button',label);btn.type='button';btn.onclick=fn;return btn
 }
 const set=vals=>{inputs.forEach((x,i)=>x.value=vals[i]);update()}
 if(/^FRNT_FAN/.test(r.SensorName))button('Quiet · 300 / 500 / 500',()=>set([300,500,500]))
 button('Factory · 600 / 700 / 700',()=>set([600,700,700]))
 if(previous.has(r.SensorName))button('Previous',()=>set(previous.get(r.SensorName)))
 button('Reset',()=>set(before))
 const save=button('Apply',apply);save.className='f5save'
 const values=()=>inputs.map(x=>Number(x.value))
 function update(){
  const v=values(),[a,b,c]=v,rpm=r.SensorReading/1000
  const errors=inputs.map((el,i)=>el.validity.badInput?'Enter a number.':el.value===''?'Required.':
   v[i]<100?'Minimum 100 RPM.':v[i]>=initial[3]?'Below '+initial[3]+' RPM.':
   !Number.isInteger(v[i])||v[i]%100?'Use 100 RPM steps.':'')
  if(!errors.some(Boolean)){
   if(a>b)errors[0]='Must not exceed Critical.'
   if(b>c)errors[1]='Must not exceed Warning.'
  }
  const valid=!errors.some(Boolean)
  inputs.forEach((el,i)=>{
   const err=document.getElementById('lower-error-'+i)
   el.setAttribute('aria-invalid',String(!!errors[i]));err.textContent=errors[i];err.hidden=!errors[i]
  })
  save.disabled=busy||!valid||eq(v,before);meter.hidden=!valid
  const target=Math.max(1000,rpm+200,c+200)
  bar.style.width=100*c/target+'%';mark.style.left=100*rpm/target+'%'
  preview.dataset.warn=String(!valid||rpm<=c)
  preview.textContent=!valid?'Check the highlighted limits.':
   'Draft · '+v.join(' / ')+' RPM · '+(rpm<=c?'At or below the draft warning limit':'Above the draft warning limit')+
   (eq(v,before)?' · No changes':' · Not applied')
 }
 update()
 async function apply(){
  update()
  if(save.disabled||current!==r||!eligible(r,SENSORINFO_DATA))return
  const v=values(),name=r.SensorName
  if(!confirm('Apply lower limits to '+name+' only?\nNon-recoverable / Critical / Warning (RPM)\n'+before.join(' / ')+'  →  '+v.join(' / ')+'\nUpper limits and fan speed control will not be changed.'))return
  busy=true;box.querySelectorAll('input,button').forEach(x=>x.disabled=true)
  let posted=false,success=false,message
  note.textContent='Checking current limits…'
  const find=rows=>rows.find(x=>x?.SensorName===name)
  try{
   const rows=await request(),live=find(rows)
   if(current!==r||!eligible(live,rows)||!eq(limits(live),initial)||!admin())throw Error('Sensor, permission or limits changed. Refresh to continue.')
   const [LNR,LC,LNC]=v,[,,,UNC,UC,UNR]=initial
   const fields={SensorNumber:+live.SensorNumber,OwnerLUN:+live.OwnerLUN,SensorType:4,SettableReadableFlags:7,LNR,LC,LNC,UNR,UC,UNC}
   note.textContent='Saving and checking all six thresholds…'
   posted=true
   await request(fields)
   for(const delay of [650,1650]){
    await new Promise(next=>setTimeout(next,delay))
    const check=await request(),actual=find(check)
    if(eligible(actual,check)&&eq(limits(actual),[...v,...initial.slice(3)])){
     previous.set(name,before);Object.assign(r,actual);success=true
     message=name+' saved and verified · '+v.join(' / ')+' RPM'
     break
    }
   }
   if(!success)throw Error('Readback differs from the requested settings.')
  }catch(e){
   message=name+' · '+(posted?'Write unverified. Check the readings before trying again. ':'No changes sent. ')+e.message
  }finally{
   try{
    if(success){
     const keep=current?.SensorName
     updateSensors()
     const selected=Array.from(document.querySelectorAll('#_infoLeft .listgrid tr')).find(x=>x.cells[0]?.textContent.trim()===keep)
     if(selected)selected.click()
    }
   }catch(e){message+=' · Refresh to update the list.'}
   busy=false
   setup(current)
   const out=document.getElementById('f5result')||add(document.querySelector('.uSensorToolbar')||box.parentElement,'output')
   out.id='f5result';out.setAttribute('role','status');out.textContent=message;out.dataset.warn=String(!success)
   if(!success&&current===r)box.querySelectorAll('input,button').forEach(x=>x.disabled=true)
  }
 }
}
window.rc5Fan=setup
})()
