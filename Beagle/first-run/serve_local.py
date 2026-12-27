# Claude's: one folder served to this machine alone, with the headers a page elsewhere needs to be let read it.
import http.server, socketserver, sys, os
os.chdir(sys.argv[1])
class H(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header('Access-Control-Allow-Origin', '*'); self.send_header('Access-Control-Allow-Private-Network', 'true'); super().end_headers()
    def do_OPTIONS(self):
        self.send_response(204); self.send_header('Access-Control-Allow-Methods', 'GET'); self.send_header('Access-Control-Allow-Headers', '*'); self.end_headers()
    def log_message(self, f, *a): sys.stderr.write("served: " + (f % a) + "\n")
socketserver.TCPServer.allow_reuse_address = True
socketserver.TCPServer(('127.0.0.1', 8765), H).serve_forever()
