# AI Render 시험용 가짜 서버(127.0.0.1만). 요청 내용을 build/test/fake/에 남긴다.  python fakeai.py <포트> <사진> <영상>
import urllib.request, sys, json, base64, os, time, threading, urllib.parse, uuid, io
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
P=int(sys.argv[1]); IMG=open(sys.argv[2],'rb').read(); VID=open(sys.argv[3],'rb').read(); B=f'http://127.0.0.1:{P}'; D='build/test/fake'; os.makedirs(D,exist_ok=True)
log=open(D+'/log.txt','w',encoding='utf-8'); polls={}; kinds={}; expired=[True]
def L(*a): print(*a,file=log,flush=True)
def short(o):
    if isinstance(o,dict): return {k:short(v) for k,v in o.items()}
    if isinstance(o,list): return [short(v) for v in o]
    return o[:60]+f'...({len(o)})' if isinstance(o,str) and len(o)>2000 else o
class H(BaseHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(s,*a): pass
    def out(s,b,c=200,t='application/json',h={}):
        b=b if isinstance(b,bytes) else json.dumps(b).encode(); s.send_response(c); s.send_header('Content-Type',t); s.send_header('Content-Length',str(len(b)))
        for k,v in h.items(): s.send_header(k,v)
        s.end_headers(); s.wfile.write(b)
    def body(s): return s.rfile.read(int(s.headers.get('Content-Length') or 0))
    def do_PUT(s): b=s.body(); n=s.path.split('/')[-1]; open(f'{D}/up_{n}','wb').write(b); L('PUT',s.path,s.headers.get('Content-Type'),len(b)); s.out(b'',200)
    def do_GET(s):
        u=urllib.parse.urlparse(s.path); q=dict(urllib.parse.parse_qsl(u.query)); L('GET',s.path[:200],'key' if s.headers.get('x-goog-api-key') else '')
        if u.path=='/v1beta/models': return s.out({'models':[{'name':'models/gemini-nano-banana-3','displayName':'Nano Banana 3','supportedGenerationMethods':['generateContent']},{'name':'models/gemini-3-pro-image','displayName':'Nano Banana Pro','supportedGenerationMethods':['generateContent']},{'name':'models/gemini-2.5-flash','displayName':'Gemini 2.5 Flash','supportedGenerationMethods':['generateContent']}]})
        if u.path.startswith('/v1beta/operations/'):
            n=polls[u.path]=polls.get(u.path,0)+1; return s.out({'done':True,'response':{'generateVideoResponse':{'generatedSamples':[{'video':{'uri':B+'/file/v.mp4?alt=media'}}]}}} if n>8 else {'name':'x'})
        if u.path=='/file/v.mp4': return s.out(VID,t='video/mp4')
        if u.path=='/file/i.jpg': return s.out(IMG,t='image/jpeg')
        if 'oauth-protected-resource' in u.path: return s.out({'authorization_servers':[B],'scopes_supported':['openid','offline_access']})
        if 'oauth-authorization-server' in u.path: return s.out({'authorization_endpoint':B+'/authorize','token_endpoint':B+'/token','registration_endpoint':B+'/register'})
        if u.path=='/authorize':
            r=q['redirect_uri']; threading.Thread(target=lambda:(time.sleep(1),urllib.request.urlopen(r+'?code=abc&state='+q['state']).read())).start(); assert q['code_challenge_method']=='S256'; return s.out(b'ok',t='text/plain')
        s.out({'error':{'message':'not found'}},404)
    def do_POST(s):
        b=s.body(); p=s.path
        if p=='/register': L('register',b.decode()); return s.out({'client_id':'cid1'},201)
        if p=='/token': L('token',b.decode()[:60]); return s.out({'access_token':'tok-'+uuid.uuid4().hex[:6],'refresh_token':'ref1'})
        j=json.loads(b)
        if p=='/mcp': return s.mcp(j)
        L('POST',p,json.dumps(short(j),ensure_ascii=False)[:9000]); time.sleep(2)
        if not s.headers.get('x-goog-api-key'): return s.out({'error':{'message':'no key'}},401)
        if 'predictLong' in p:
            if 'inlineData' in j['instances'][0]['image']: return s.out({'error':{'message':'`inlineData` isn\'t supported by this model.'}},400)
            return s.out({'name':'operations/o'+uuid.uuid4().hex[:5]})
        if 'gemini-2.5-flash:' in p: return s.out({'candidates':[{'content':{'parts':[{'text':'ANALYSIS: a ball and a post.'}]}}]})
        t=json.dumps(j)
        if 'FAILTEST' in t: return s.out({'candidates':[{'finishReason':'IMAGE_SAFETY','content':{'parts':[{'text':'cannot do that'}]}}]})
        n=3 if 'LAYER' in j['contents'][0]['parts'][-1]['text'][:20].upper() else 1
        s.out({'candidates':[{'content':{'parts':[{'text':'here'}]+[{'inlineData':{'mimeType':'image/jpeg','data':base64.b64encode(IMG).decode()}}]*n}}]})
    def mcp(s,j):
        a=s.headers.get('Authorization','')
        if not a.startswith('Bearer tok-'): return s.out({'error':'x'},401,h={'WWW-Authenticate':f'Bearer resource_metadata="{B}/.well-known/oauth-protected-resource/mcp", scope="openid offline_access"'})
        m=j['method']; R=lambda r:s.out(('event: message\ndata: '+json.dumps({'jsonrpc':'2.0','id':j.get('id'),'result':r})+'\n\n').encode(),t='text/event-stream',h={'Mcp-Session-Id':'s1'})
        if m=='initialize': return R({'protocolVersion':'2025-06-18'})
        if m.startswith('notifications'): return s.out(b'',202)
        assert s.headers.get('Mcp-Session-Id')=='s1'; n=j['params']['name']; g=j['params']['arguments']; L('TOOL',n,json.dumps(short(g),ensure_ascii=False)[:9000]); T=lambda o:R({'content':[{'type':'text','text':json.dumps(o)}]})
        if n=='models_explore':
            if g['action']=='list': v=g['type']=='video'; return T({'items':[{'id':'auto','name':'Auto'}]+([{'id':'seedance_2_5','name':'Seedance 2.5','output_type':'video','medias':[{'roles':['start_image','image_references']}]},{'id':'kling3_0','name':'Kling 3.0','output_type':'video','medias':[{'roles':['start_image','end_image']}]}] if v else [{'id':'gpt_image_2','name':'GPT Image 2','output_type':'image','medias':[{'roles':['image']}]},{'id':'nano_banana_3','name':'Nano Banana 3','output_type':'image','medias':[{'roles':['image_references','mask']}]}]),'has_more':False})
            i=g['model_id']; return T({'id':i,'name':i,'parameters':[{'name':'resolution','options':['480p','720p','1080p'] if 'seed' in i else ['1k','2k','4k'],'default':'1k'}]+([{'name':'mode','options':['text-to-video','omni_reference']},{'name':'duration','min':4,'max':30}] if 'seed' in i else []),'medias':[{'roles':['start_image','image_references','video_references'] if 'seed' in i else ['image'] if 'gpt' in i else ['image_references','mask']}],'aspect_ratios':['auto','1:1','16:9','9:16']})
        if n.startswith('estimate'): return T({'cost':{'credits':0.75,'credits_exact':0.75 if 'image' in n else 35},'quote_ref':'q'})
        if n=='balance': return T({'credits':1234.5})
        if n=='media_upload': i=str(uuid.uuid4()); return T({'uploads':[{'media_id':i,'upload_url':f'{B}/put/{i[:4]}_{g["filename"]}'}]})
        if n=='media_confirm': return T({'ok':True})
        if n.startswith('generate'): i=str(uuid.uuid4()); kinds[i]='video' in n; return T({'results':[{'id':i,'status':'queued'}]})
        if n=='jobs_wait': i=g['jobs'][0]['job_id']; c=polls[i]=polls.get(i,0)+1; time.sleep(2); return T({'all_terminal':c>2,'jobs':[{'job_id':i,'status':'completed' if c>2 else 'in_progress','result':{'url':B+('/file/v.mp4' if kinds[i] else '/file/i.jpg')} if c>2 else None}]})
        R({'isError':True,'content':[{'type':'text','text':'unknown tool'}]})
ThreadingHTTPServer(('127.0.0.1',P),H).serve_forever()
