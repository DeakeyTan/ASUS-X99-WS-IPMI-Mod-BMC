import re,base64,hashlib
from pathlib import Path
src=Path(__file__).resolve().parents[1]/'src'
def once(s,x,y):
 assert s.count(x)==1,(x,s.count(x))
 return s.replace(x,y)
def cut(s,x,y,new=''):
 a=s.index(x);b=s.index(y,a)
 return s[:a]+new+s[b:]
def ui(d):
 def get(k):return d[k].decode('utf8')
 def put(k,v):d[k]=v.encode()
 for k in list(d):
  if k.endswith(('.html','.js')):
   d[k]=d[k].replace(b'2.2 RC12',b'2.2 RC13').replace(b'22r12',b'22r13')
 a='index_imp.js'
 x=once(get(a),'loadFrames();\n\tapplication_init();','application_init();\n\trcSession13.start();')
 x=cut(x,'function getActiveConsoleStatus()', 'function openHelp(', (src/'session.js').read_text()+'\n')
 x=cut(x,'var greq = getMethod();','function unload_flash_resp()', 'var flashreq = getMethod();\n')
 x=cut(x,'if(greq)\n','if(flashreq)\n')
 x=cut(x,'\t\t} else {\n\t\t\tgreq.send(null);','\n\t}\n}', '\t\t\tfnCookie.erase("SessionCookie");\n\t\t}')
 put(a,x)
 a='impl/login_imp.js'
 x=cut(get(a),'\tvar recent=Date.now()', '\t//clear previous lastpage cookies')
 x=once(x,'fnCookie.erase("SessionCookie");','if(!top.rcSession13)fnCookie.erase("SessionCookie");')
 x=once(x,'xmit.get({url:"/rpc/WEBSES/validate.asp",onrcv:validatePrevLoginRes, status:""});','''var note=top.rcSession13 && top.rcSession13.notice();
 if(note)$("msglbl").textContent=note;
 else if(!top.rcSession13)xmit.get({url:"/rpc/WEBSES/validate.asp",onrcv:validatePrevLoginRes, status:""});''')
 x=once(x,'function loadMain()\n{','function loadMain()\n{\n if(top.rcSession13)top.rcSession13.active();')
 x=once(x,'if (userDetails.EXTENDED_PRIV != undefined &&','top.fnCookie.erase("Extendedpriv");\n\t\t\tif (userDetails.EXTENDED_PRIV != undefined &&')
 put(a,x)
 for a in ('impl/header_imp.js','impl/header_imp20rc.js'):
  x=once(get(a),"if(top.user.name=='')","if(!top.rcSession13 && top.user.name=='')")
  x=x.replace("$('username').innerHTML = top.user.name","$('username').textContent = top.user.name")
  put(a,x)
 a='lib/xmit.js'
 x=get(a)
 for field in ('Content-length','Connection'):
  x,n=re.subn(r'(?mi)^[ \t]*this\.xmldoc\.setRequestHeader\("'+field+'",[^\n]*\n','',x)
  assert n==1
 x=once(x,'if (this.url.indexOf("WEBSES") == -1)','''if (/\\/(WEBSES\\/|getrole\\.asp| getactiveconsolestatus\\.asp)/i.test(this.url)) {
             this.xmldoc.setRequestHeader("Cache-Control","no-cache, no-store");
             this.xmldoc.setRequestHeader("Pragma","no-cache");
           }
           if (this.url.indexOf("WEBSES") == -1)'''.replace('| getactive','|getactive'))
 put(a,x)
 icon='<link rel="icon" href="data:image/svg+xml,'+__import__('urllib.parse',fromlist=['quote']).quote('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32"><rect width="32" height="32" rx="6" fill="#00785b"/><path fill="none" stroke="white" stroke-width="2" d="M6 8h20v14H6zM11 26h10M16 22v4M10 12l3 3-3 3M16 18h5"/></svg>',safe='')+'">'
 put('index.html',once(get('index.html'),'<head>','<head>\n'+icon))
 a='page/h5_kvm_22r12.html'
 x=once(get(a),'<link rel="icon" href="data:,">',icon)
 x=once(x,'</style>',(src/'mobile.css').read_text()+'\n</style>')
 x=once(x,"$('count').textContent=d.size+' · '+d.frames+(d.frames===1?' frame':' frames')", """const count=$('count')
    if(!count.lastElementChild||count.firstChild.nodeValue!==d.size){
     const total=document.createElement('span');total.className='frameTotal';count.replaceChildren(document.createTextNode(d.size),total)
    }
    count.lastElementChild.textContent=' · '+d.frames+(d.frames===1?' frame':' frames')""")
 x=once(x,"'/page/h5_kvm_22r13.html'].includes", "'/page/h5_kvm_22r12.html','/page/h5_kvm_22r13.html'].includes")
 def csp(x):return base64.b64encode(hashlib.sha256(x.split('<script>')[1].split('</script>')[0].encode()).digest()).decode()
 x,n=re.subn(r"(?<=script-src 'sha256-)[a-zA-Z0-9+/=]+",csp(x),x)
 assert n==1
 for k in [*d,'page/h5_kvm_22r13.html']:
  if k.startswith('page/h5_kvm_') or k=='page/jviewer_launch.html':put(k,x)
 # An old outer page can outlive a firmware update. Refresh fixed-name cache
 # entries once on a verified RC13 authenticated entry. Never disrupt flashing.
 a='page/main.html'
 x=once(get(a), "const loaded='22r13'",'''if(!top.rcSession13&&!top.gFlashMode&&window.fetch&&!top.rc13Warmed){
   top.rc13Warmed=true
   ;(async()=>{for(const url of ['/index_imp.js','/impl/login_imp.js','/lib/xmit.js','/impl/header_imp.js','/index.html','/page/login.html']){
    if(top.gFlashMode||window!==top.mainFrame)break
    try{const r=await fetch(url,{cache:'reload',redirect:'error',credentials:'same-origin'});if(r.ok)await r.arrayBuffer()}catch(_){}
   }})()
  }
  const loaded='22r13' ''')
 # Bind the version shown in About to fixed-name files as well.
 fixed=('index.html','index_imp.js','lib/xmit.js','impl/header_imp.js','impl/login_imp.js','page/login.html','page/h5_kvm_22r13.html')
 tag=hashlib.sha256(b'\0'.join(d[k] for k in fixed)).hexdigest()[:16]
 x=once(x,'</head>','<meta name="asmb12-shell" content="'+tag+'"></head>')
 put(a,x)
