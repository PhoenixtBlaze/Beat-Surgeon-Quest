# The test program can't look up names outside Android, so this passes its (still encrypted) traffic on
import socket, socketserver, threading
class H(socketserver.StreamRequestHandler):
    def handle(self):
        host, port = self.rfile.readline().split()[1].decode().rsplit(":", 1)
        while self.rfile.readline().strip(): pass
        there = socket.create_connection((host, int(port)), 15)
        self.connection.sendall(b"HTTP/1.1 200 OK\r\n\r\n")
        def pump(a, b):
            try:
                while d := a.recv(65536): b.sendall(d)
            except OSError: pass
            for s in (a, b):
                try: s.shutdown(socket.SHUT_RDWR)
                except OSError: pass
        t = threading.Thread(target=pump, args=(there, self.connection)); t.start()
        pump(self.connection, there); t.join()
socketserver.ThreadingTCPServer.allow_reuse_address = True
socketserver.ThreadingTCPServer(("127.0.0.1", 8899), H).serve_forever()
