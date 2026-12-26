r"""A server on this PC for tests\packages.ps1 (FOLDER PORT): with ranges (curl -C -), and faults: /damaged/ (one byte changed), /slow/ (4 MB/s), /old/ (format 2)"""
import http.server, os, sys, time
D=sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self,f,*a): print(self.path,self.headers.get('Range'),a[1],flush=True)
    def do_GET(self):
        mode,_,name=self.path.strip('/').rpartition('/'); p=f'{D}/{name}'
        if '..' in self.path or not os.path.isfile(p): self.send_error(404); return
        if name=='packages.txt' and mode=='old':
            b=open(p,'rb').read().replace(b'format = 1',b'format = 2'); self.send_response(200); self.send_header('Content-Length',str(len(b))); self.end_headers(); self.wfile.write(b); return
        n=os.path.getsize(p); r=self.headers.get('Range'); at=int(r[6:].split('-')[0]) if r else 0
        if at>=n: self.send_error(416); return
        self.send_response(206 if r else 200)
        if r: self.send_header('Content-Range',f'bytes {at}-{n-1}/{n}')
        self.send_header('Accept-Ranges','bytes'); self.send_header('Content-Length',str(n-at)); self.end_headers()
        with open(p,'rb') as f:
            f.seek(at); first=True
            while b:=f.read(1<<18):
                if mode=='damaged' and first and name.endswith('.zip') : b=bytes([b[0]^1])+b[1:]; first=False
                try: self.wfile.write(b)
                except OSError: return
                if mode=='slow' and name.endswith('.zip'): time.sleep(.06)
http.server.ThreadingHTTPServer(('127.0.0.1',int(sys.argv[2])),H).serve_forever()
