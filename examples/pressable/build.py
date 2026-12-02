import json, urllib.request
B='http://127.0.0.1:8770/api/mcp'; DEV='reterminal_sticky_b064dc'
def call(method, path, body=None):
    req=urllib.request.Request(B+path, data=json.dumps(body).encode() if body is not None else None, method=method, headers={'Content-Type':'application/json'})
    try:
        with urllib.request.urlopen(req, timeout=60) as r: return json.loads(r.read() or b'{}')
    except urllib.error.HTTPError as e: return {'_status':e.code, 'body': e.read().decode()[:600]}

ROOMS=[('living','Living room','3 lamps','ph-lamp',16),('kitchen','Kitchen','Spots','ph-cooking-pot',214),('bedroom','Bedroom','2 lamps','ph-bed',412),('porch','Porch','Lantern','ph-door-open',610)]
SCENES=[('Morning','ph-sun-horizon',412),('Away','ph-suitcase-rolling',542),('Night','ph-moon-stars',672)]
tiles=''.join(f'<div class="tile" style="left:{x}px;top:100px;width:174px;height:170px"><i class="ph {ic}"></i><b>{name}</b><span>{sub}</span></div>' for _,name,sub,ic,x in ROOMS)
keys=''.join(f'<div class="tile key" style="left:{x}px;top:310px;width:112px;height:154px"><i class="ph {ic}"></i><b>{name}</b></div>' for name,ic,x in SCENES)
html=f'''<div class="dash">
<div class="head"><div><h1>Good evening</h1><p>Wednesday 2 December</p></div>
<div class="wx"><i class="ph ph-cloud-sun"></i><div><b>12°</b><span>Partly cloudy</span></div></div></div>
{tiles}
<div class="tile play" style="left:16px;top:310px;width:372px;height:154px"><div class="art"><i class="ph ph-vinyl-record"></i></div><small>NOW PLAYING</small></div>
<small class="cap" style="left:412px;top:286px">SCENES</small><small class="cap" style="left:16px;top:286px">MUSIC</small>
{keys}</div>'''
css='''*{box-sizing:border-box;margin:0}.dash{position:absolute;inset:0;background:#fff;color:#000;font-family:Inter,system-ui,sans-serif}
.head{position:absolute;left:16px;right:16px;top:10px;height:78px;display:flex;justify-content:space-between;align-items:center}
h1{font-size:38px;font-weight:700;letter-spacing:-1px}.head p{font-size:17px;color:#555;margin-top:2px}
.wx{display:flex;align-items:center;gap:12px}.wx i{font-size:54px}.wx b{font-size:34px;display:block;line-height:1}.wx span{font-size:15px;color:#555}
.tile{position:absolute;border:2px solid #000;border-radius:18px;padding:16px;display:flex;flex-direction:column;justify-content:flex-end}
.tile i{font-size:44px;position:absolute;left:14px;top:14px}.tile b{font-size:21px;font-weight:700}.tile span{font-size:15px;color:#555}
.key{align-items:center;justify-content:center;gap:8px}.key i{position:static;font-size:46px}.key b{font-size:18px}
.play{justify-content:flex-start}.play small{position:absolute;left:142px;top:20px;font-size:12px;letter-spacing:2px;color:#555;font-weight:700}
.art{position:absolute;left:16px;top:16px;width:110px;height:118px;border-radius:12px;background:#aaa;display:grid;place-items:center}.art i{position:static;font-size:70px;color:#fff}
.cap{position:absolute;font-size:12px;letter-spacing:2px;color:#555;font-weight:700}'''
page=None
for p in call('GET','/pages').get('pages',[]):
    if p.get('name')=='Pressable demo': page=p['id']
if not page: page=call('POST','/pages',{'name':'Pressable demo','w':800,'h':480})['id']
cur=call('GET',f'/pages/{page}/canvas')
doc={'w':800,'h':480,'els':[{'id':'dash','kind':'code','x':0,'y':0,'w':800,'h':480,'html':html,'css':css,'js':''}]}
body=dict(doc)
if 'rev' in cur: body['rev']=cur['rev']
print('canvas', {k:v for k,v in call('PUT',f'/pages/{page}/canvas',body).items() if k in('ok','rev','_status','body','error')})

def pill(key):
    return [{"type":"box","anchor":"top-right","x":-12,"y":12,"w":54,"h":28,"radius":"full","fill":"#000000","when":key,"children":[{"type":"text","text":"ON","anchor":"center","font":"semibold","font_size":14,"letter_space":1,"color":"#ffffff"}]},
            {"type":"box","anchor":"top-right","x":-12,"y":12,"w":54,"h":28,"radius":"full","border":"#000000","border_width":2,"unless":key,"children":[{"type":"text","text":"OFF","anchor":"center","font":"semibold","font_size":14,"letter_space":1,"color":"#000000"}]}]
kids=[]
actions={}; data={"playing":True,"mode":"Morning","track":"Weightless","artist":"Marconi Union"}
for key,name,sub,ic,x in ROOMS:
    kids.append({"type":"box","x":x,"y":100,"w":174,"h":170,"radius":18,"bind":key,"toggle":True,"action":key+".tap","on":{"border":"#000000","border_width":7},"children":pill(key)})
    actions[key+".tap"]={"set":key}; data[key]=key in('living','porch')
kids += [
 {"type":"text","bind":"track","x":158,"y":352,"w":150,"font":"semibold","font_size":24,"color":"#000000"},
 {"type":"text","bind":"artist","x":158,"y":384,"w":150,"font":"regular","font_size":17,"color":"#555555"},
 {"type":"box","x":308,"y":355,"w":64,"h":64,"radius":"full","fill":"#ffffff","border":"#000000","border_width":3,"color":"#000000","bind":"playing","toggle":True,"action":"play.tap",
  "on":{"fill":"#000000","color":"#ffffff"},"children":[{"type":"icon","icon":"pause","size":30,"anchor":"center","when":"playing"},{"type":"icon","icon":"play","size":30,"anchor":"center","unless":"playing"}]}]
actions["play.tap"]={"set":"playing"}
for name,ic,x in SCENES:
    kids.append({"type":"box","x":x,"y":310,"w":112,"h":154,"radius":18,"bind":"mode","is":name,"action":"mode."+name,"on":{"border":"#000000","border_width":7},
                 "children":[{"type":"box","anchor":"top-right","x":-12,"y":12,"w":16,"h":16,"radius":"full","fill":"#000000","when":"mode","is":name}]})
    actions["mode."+name]={"set":"mode","to":name}
scene={"scene":0,"pad":0,"pages":[{"id":"home","title":"Home","background":"bg","root":{"type":"box","children":kids}}],
       "data":data,"sources":{"bg":{"picture":{"page":page},"every":200}},"actions":actions}
json.dump(scene,open('pressable.json','w'),indent=1)
old=call('GET',f'/native/{DEV}/scene')
import os
if not os.path.exists('backup-scene.json'): json.dump(old.get('scene'),open('backup-scene.json','w'))
print('scene', call('PUT',f'/native/{DEV}/scene',{'scene':scene}), 'page', page)
