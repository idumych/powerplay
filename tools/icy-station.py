#!/usr/bin/env python3
# icy-station.py MP3 [PORT]  — a stand-in Internet radio station for tests.
#
# Sends MP3 (looped) at 128 kbit/s like an Icecast/Shoutcast server, with
# ICY metadata every 8000 bytes: the title is "Song N", N going up every
# 5 s from 0 on each connection. Make MP3 without a Xing/Info header, or the
# decoder stops at the file's length when it loops:
#   ffmpeg -i tone-20dB.wav -c:a libmp3lame -b:a 128k -write_xing 0 station.mp3
import socketserver
import sys
import time

MP3 = open(sys.argv[1], 'rb').read()
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 8766
RATE = 16000		# bytes a second: 128 kbit/s
META = 8000			# icy-metaint


class Station(socketserver.StreamRequestHandler):
	def handle(self):
		while self.rfile.readline().strip():
			pass
		self.wfile.write(b"HTTP/1.0 200 OK\r\nContent-Type: audio/mpeg\r\n"
			b"icy-name: Test FM\r\nicy-genre: Test\r\nicy-br: 128\r\n"
			b"icy-metaint: %d\r\n\r\n" % META)
		position, sent, start = 0, 0, time.time()
		try:
			while True:
				chunk = MP3[position:position + META]
				if len(chunk) < META:
					chunk += MP3[:META - len(chunk)]
				position = (position + META) % len(MP3)
				self.wfile.write(chunk)
				title = b"StreamTitle='Song %d';" % int((time.time() - start) / 5)
				blocks = (len(title) + 15) // 16
				self.wfile.write(bytes([blocks]) + title.ljust(blocks * 16, b"\0"))
				sent += META
				# A 2 s burst, then in real time
				delay = start + sent / RATE - time.time() - 2
				if delay > 0:
					time.sleep(delay)
		except (BrokenPipeError, ConnectionResetError):
			pass


socketserver.ThreadingTCPServer.allow_reuse_address = True
socketserver.ThreadingTCPServer(("0.0.0.0", PORT), Station).serve_forever()
