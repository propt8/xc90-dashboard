"""Simulated phone side of the optional route channel. No car or network services."""
import plistlib,struct,time

def setup_route(line,events,stream,key,derive,pending=None):
    def read():
        h,headers,b=events.message()
        events.send(("RTSP/1.0 200 OK\r\nCSeq: "+headers["CSeq"]+"\r\n\r\n").encode())
        x=plistlib.loads(b)
        if pending is not None and x["type"] in ("showUI","forceKeyFrame"):
            pending.append(x)
            return read()
        assert x["type"]=="iAPSendMessage", x["type"]
        return x["params"]["data"]
    marker=bytes.fromhex("ff 55 02 00 ee 10")
    assert read()==marker
    # The phone is busy while the main screen starts. Ignore the first request.
    assert read()==marker
    def push(b):
        line.ask("POST","/command",dict(type="iAPSendMessage",params=dict(data=b)))
    def wrap(b):return b+bytes([-sum(b)&255])
    def packet(i,b,flags=64,sid=10):
        return wrap(struct.pack(">HHBBBB",0xff5a,len(b)+10,flags,i,0,sid))+wrap(b)
    def message(i,tag,b=b''):
        return packet(i,struct.pack(">HHH",0x4040,6+len(b),tag)+b)
    def response(tag):
        b=read()
        assert sum(b[:9])%256==sum(b[9:])%256==0 and b[9:11]==b'@@' and int.from_bytes(b[13:15],"big")==tag
        return b[15:-1]
    def ack():assert len(read())==9
    # The control path acknowledges all probes, but no return stream for 12s.
    for _ in range(4): assert read()==marker
    for _ in range(4):
        time.sleep(2)
        line.ask("POST","/feedback")
    # No user action or late SETUP yet. Auto HUD retries once after H01.
    assert read()==marker
    def chan(uuid):
        return line.ask('SETUP','/1',{'streams':[dict(type=130,clientTypeUUID=uuid,seed=82)]})['streams']
    assert not chan("unrelated")
    meta=chan('E9459FD0-BCAD-4C45-820F-1E72447EF2F2')[0]
    assert meta["type"]==130 and meta["streamID"]==1
    tunnel=stream(meta['dataPort'])
    tunnel.on(derive(key,'DataStream-Salt82','DataStream-Output-Encryption-Key'),bytes(32))
    def deliver(data):
        header=struct.pack('>I4s8x4s12x',32+len(data),b'asyn',b'comm')
        tunnel.send(header+data,pieces=12)
    assert read()==marker  # next probe in the same recovery cycle
    deliver(marker[:2]); deliver(marker[2:])
    syn=read()
    assert syn[4]==128 and sum(syn[:9])%256==0
    assert read()==syn
    push(marker) # late duplicate detection response
    push(packet(1,syn[9:-1],128,0)); ack()
    push(wrap(struct.pack(">HHBBBB",0xff5a,9,64,1,0,0)))
    push(message(2,0x1d00)); ack()
    assert b"HUD" in response(0x1d01)
    push(message(3,0x1d02)); ack()
    push(message(4,0xaa00)); ack(); assert len(response(0xaa01))>20
    push(message(5,0xaa02,bytes.fromhex("0018 0000")+bytes(range(20)))); ack()
    assert len(response(0xaa03))>20
    push(message(6,0xaa05)); ack(); assert response(0x5200)==bytes.fromhex("0004 0002")
    turn=message(7,0x5202,bytes.fromhex('0006 0001 0002 0005 0003 01'))
    deliver(turn[:11]);deliver(turn[11:]);ack()
    guidance=message(8,0x5201,bytes.fromhex('0005 0001 01 0006 000d 0002 0008 000a 00000190'))
    deliver(guidance);ack()
    time.sleep(3.12)
    deliver(message(9,0x5201,bytes.fromhex('0005 0001 00')));ack()
    time.sleep(.12)
    line.ask("TEARDOWN","/1",dict(streams=[dict(type=130,streamID=1)]))
    tunnel.s.close()
    # A new return stream within the same connection should still be accepted.
    meta=chan('e9459fd0-bcad-4c45-820f-1e72447ef2f2')[0]
    again=stream(meta['dataPort'])
    assert read()==marker
    line.ask("TEARDOWN","/1",dict(streams=[dict(type=130,streamID=1)]))
    again.s.close()
