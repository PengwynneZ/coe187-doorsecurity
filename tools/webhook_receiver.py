"""LAN-only notification test endpoint. No dependencies outside Python 3."""
import argparse
import json
from http.server import BaseHTTPRequestHandler, HTTPServer
from datetime import datetime, timezone

p = argparse.ArgumentParser()
p.add_argument('--port', type=int, default=8080)
p.add_argument('--fail', action='store_true', help='Return HTTP 500 to test retry')
args = p.parse_args()
seen = set()

class Receiver(BaseHTTPRequestHandler):
    def do_POST(self):
        if self.path != '/event':
            self.send_error(404); return
        try:
            n = int(self.headers.get('Content-Length','0'))
            if not 0 < n <= 8192: raise ValueError('invalid size')
            obj = json.loads(self.rfile.read(n))
            event_id = obj['event_id']
            if not isinstance(event_id,str): raise ValueError('invalid event_id')
        except (ValueError, KeyError, TypeError):
            self.send_error(400); return
        if args.fail:
            print('SIMULATED FAILURE',event_id,flush=True)
            self.send_error(500); return
        duplicate = event_id in seen
        seen.add(event_id)
        print(json.dumps({'received_utc':datetime.now(timezone.utc).isoformat(), 'duplicate':duplicate, **obj}),flush=True)
        body = b'{"ok":true}'
        self.send_response(200)
        self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(body)))
        self.end_headers()
        self.wfile.write(body)

print(f'Listening on port {args.port}; POST /event; failure mode={args.fail}',flush=True)
HTTPServer(('0.0.0.0',args.port),Receiver).serve_forever()
