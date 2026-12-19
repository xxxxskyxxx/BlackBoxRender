# 업데이트 시험용 가짜 릴리스 서버(127.0.0.1만).  python tools/fakeupd.py 포트 버전 설치파일 [badsha|badsize]
# 렌더 창을 SKYGI_UPDATE_TEST=http://127.0.0.1:포트 로 띄우면 깃허브 대신 여기에 새 버전을 묻는다
import hashlib, http.server, json, sys
port, ver, path = int(sys.argv[1]), sys.argv[2], sys.argv[3]; mode = sys.argv[4] if len(sys.argv) > 4 else ''
data = open(path, 'rb').read(); base = 'http://127.0.0.1:%d' % port
sha = hashlib.sha256(data).hexdigest() if mode != 'badsha' else '0' * 64
rel = {'tag_name': 'v' + ver, 'html_url': base + '/tag/v' + ver, 'assets': [{'name': 'BlackBoxRender_Setup.exe', 'browser_download_url': base + '/download/v' + ver + '/BlackBoxRender_Setup.exe', 'size': len(data) + (1 if mode == 'badsize' else 0), 'digest': 'sha256:' + sha}]}
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        print('GET', self.path, '| agent:', self.headers.get('User-Agent'), '| headers:', sorted(k for k in self.headers.keys()), flush=True)
        if self.path == '/releases/latest': b, t = json.dumps(rel).encode(), 'application/json'
        elif self.path.startswith('/download/'): b, t = data, 'application/octet-stream'
        else: self.send_error(404); return
        self.send_response(200); self.send_header('Content-Type', t); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def log_message(self, *a): pass
http.server.HTTPServer(('127.0.0.1', port), H).serve_forever()
