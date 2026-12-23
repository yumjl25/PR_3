import json, socket, struct, subprocess, tempfile, time
from pathlib import Path

with tempfile.TemporaryDirectory() as tmp, socket.socket() as server:
    server.bind(('127.0.0.1',0))
    server.settimeout(8)
    d = Path(tmp)
    state = d/'.siem-state'
    cfg = d/'test.yaml'
    cfg.write_text(f"""server:
  host: "127.0.0.1"
  port: {server.getsockname()[1]}
logging:
  agent_id: "agent-test"
  sources:
    - syslog
  send_interval: 1
  batch_size: 2
buffer:
  capacity: 3
network:
  reconnect_interval: 1
""")
    def start():
        return subprocess.Popen(['./siem_agent','--watch',d,cfg])
    def add(i):
        with (d/'syslog').open('a') as f:
            f.write(f'2026-12-22T19:20:20+07:00 ubuntu systemd[1]: test-{i}\n')
    def pending():
        return list(state.glob('batch-*.pending'))
    p=start()
    try:
        for i in range(6): add(i)
        time.sleep(1.3)
        add(6)
        for _ in range(50):
            if sum(int(x.read_text().splitlines()[0].split()[-1]) for x in pending())==7: break
            time.sleep(.1)
        else: raise AssertionError('spool incomplete')
        print('Offline OK', flush=True)
    finally:
        p.kill()
        p.wait()
    server.listen()
    p=start()
    try:
        conn,_=server.accept()
        with conn:
            conn.settimeout(6)
            f=conn.makefile('rb')
            def receive(n):
                size,=struct.unpack('!I',f.read(4))
                events=json.loads(f.read(size))['events']
                assert len(events)==n
                reply=json.dumps(dict(status='success',count=n)).encode()
                conn.sendall(struct.pack('!I',len(reply))+reply)
                return [e['raw_log'].split()[-1] for e in events]
            assert sum([receive(n) for n in (2,2,2,1)],[])==[f'test-{i}' for i in range(7)]
            t=time.monotonic()
            add(7)
            assert receive(1)==['test-7']
            assert time.monotonic()-t>=.95
            for _ in range(40):
                if not pending(): break
                time.sleep(.05)
            assert not pending()
    finally:
        p.terminate()
        try: rc=p.wait(timeout=8)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
            raise
    assert rc==0
    print('Recovery, order, timer and cleanup OK')
