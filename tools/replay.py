#!/usr/bin/env python3
"""replay.py RECORDING.jsonl [--speed 30] [--port 8099] - serves a recording (record.py) on 127.0.0.1 as ESPN did, at
--speed times its pace: each address gets the last answer recorded up to now. `make replay` runs the app's PC build on it."""
import argparse, gzip, json, time
from http.server import BaseHTTPRequestHandler, HTTPServer

def main():
    a = argparse.ArgumentParser(); a.add_argument('recording'); a.add_argument('--speed', type=float, default=30); a.add_argument('--port', type=int, default=8099)
    a = a.parse_args()
    rows = [json.loads(l) for l in open(a.recording, encoding='utf-8') if l.strip()]
    t0 = min(r['t'] for r in rows); start = time.time()
    class H(BaseHTTPRequestHandler):
        protocol_version = 'HTTP/1.1'
        def do_GET(self):
            now = t0 + (time.time() - start) * a.speed; mine = [r for r in rows if r['path'] == self.path]
            hit = None
            for r in mine:
                if r['t'] <= now or hit is None: hit = r
            body = gzip.compress(json.dumps(hit['body'] if hit else {'code': 404}, ensure_ascii=False).encode())
            self.send_response(200 if hit else 404); self.send_header('Content-Type', 'application/json'); self.send_header('Content-Encoding', 'gzip')
            self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
        def log_message(self, *x): pass
    print('serving', len(rows), 'answers,', round(max(r['t'] for r in rows) - t0), 's at', a.speed, 'x on', a.port, flush=True)
    HTTPServer(('127.0.0.1', a.port), H).serve_forever()
if __name__ == '__main__': main()
