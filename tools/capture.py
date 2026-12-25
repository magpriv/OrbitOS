"""Drive a running PPSSPP (started by run.sh with --debugger=17484) and save screenshots.
Args: steps like the astra drive.py: '@name' capture to <name>.png, 'down', 'cross', 'triangle', '1.5' sleep.
"""
import sys, time, json, base64
from websockets.sync.client import connect

for _ in range(60):
    try:
        s = connect('ws://127.0.0.1:%s/debugger' % __import__('os').environ.get('PORT', '17484'), subprotocols=['debugger.ppsspp.org'], proxy=None, max_size=16000000)
        break
    except OSError:
        time.sleep(.5)
else:
    sys.exit('PPSSPP debugger not reachable')

def send(ev, **a):
    s.send(json.dumps(dict(event=ev, **a)))
    while True:
        m = json.loads(s.recv(timeout=16))
        if m['event'] == ev: return m
        if m['event'] == 'error': print(m); return {}

def key(b, on): send('input.buttons.send', buttons={b: on})

for arg in sys.argv[1:]:
    if arg.startswith('@'):
        # The render target can be caught mid-frame (the app builds a frame in ~1 ms of every 16.7), so take
        # three, 40 ms apart, and keep the most detailed (the biggest PNG). Crop to the 480x272 panel:
        # PPSSPP sizes the buffer from what was drawn, clipped rows included.
        from PIL import Image
        best = b''
        for _ in range(3):
            send('cpu.stepping', enabled=True)
            r = send('gpu.buffer.renderColor', type='uri')
            send('cpu.resume')
            data = base64.b64decode(r['uri'].split(',')[-1])
            if len(data) > len(best): best = data
            time.sleep(.04)
        open(arg[1:] + '.png', 'wb').write(best)
        im = Image.open(arg[1:] + '.png')
        if im.size != (480, 272): im.crop((0, 0, 480, 272)).save(arg[1:] + '.png')
        print('saved', arg[1:] + '.png')
    elif arg[0].isdigit():
        time.sleep(float(arg))
    else:
        key(arg, True); time.sleep(.1); key(arg, False); time.sleep(.15)
