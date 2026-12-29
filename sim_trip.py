"""Add readTrip() and a fixed test record to the pinned window simulator, in memory only."""
import importlib.util
import struct
import sys

file = sys.argv.pop(1)
spec = importlib.util.spec_from_file_location('dashboard_sim',file)
sim = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sim)

class TripSim(sim.TileSim):
    def q_connect_QObject(self, ret, sender, signal, recv, slot, how, *args):
        name = self.cstr(signal)[1:].decode().split('(')[0]
        actions = {'readTrip':'onTrip()', 'endTrip':'onEnd()', 'beginTrip':'onBegin()', 'saveTrip':'onSave()', 'hookKey':'onPair(int)', 'uploadTrip':'onUpload()'}
        if name not in actions:
            return super().q_connect_QObject(ret,sender,signal,recv,slot,how,*args)
        slots,call = self.slots(recv)
        assert self.cstr(slot)==b'1'+actions[name].encode()
        self.links[name] = recv,call,slots[actions[name]]
        self.w32(ret,1)
        return ret

    def emit(self,signal,*ints):
        if signal=='readTrip': self.diagnostic=True
        if signal=='setHook':
            for n in [0,*b'test-23',1]:
                super().emit('hookKey',n)
            return
        return super().emit(signal,*ints)

    def q_RequestStreamConnection_QVICIFStreamCore(self,this,url,*args):
        # Simulate the unit refusing a request. Never contact an actual inbox.
        dest=self.rd(self.r32(url),self.r32(url+4))
        assert dest==b'https://test-23.webhook.cool:443/',dest
        print('TEST: refused outgoing HTTPS')
        return 0

    def WriteFile(self,h,buf,n,put,*args):
        if getattr(self,'short_write',False) and 'XC90-test-' in str(getattr(self.handles[h],'name','')):
            return super().WriteFile(h,buf,n-1,put,*args)
        return super().WriteFile(h,buf,n,put,*args)

    def q_GetInstance_QVICIFCarSignal(self,*args):
        print('TEST: instance')
        return 0x7011

    def q_Initialize_QVICIFCarSignal(self,obj,*args):
        assert obj == 0x7011
        print('TEST: init')
        return 0

    def q_GetInfo_QVICIFCarSignal(self,obj,output,*args):
        assert obj == 0x7011
        if not getattr(self,'diagnostic',False):
            self.wr(output,struct.pack('<10i',0,0,0,0,0,0,0,0,0,337))
            return output
        self.diagnostic=False
        self.reads = getattr(self,'reads',0)+1
        print('TEST: read',self.reads)
        if self.reads != 3:
            self.wr(output,struct.pack('<10i',1,0x03020100,4,0,0,0,43,51,60+self.reads,337))
        else:
            self.wr(output,bytes(12))  # inconsistent record
        return output

    def q_GetInfoExtension_QVICIFCarSignal(self,obj,output,*args):
        assert obj == 0x7011
        data = bytes(range(1,14))+bytes(1)
        if self.reads==5: data=data[:2]
        if self.reads==6: data=bytes(15)
        self.wr(output,data)
        return output

    def q_GetInstance_QVICIFLocale(self,*args): return 0x7012
    def q_RequestGetTemperatureUnit_QVICIFLocale(self,*args): return 1
    def q_RequestGetClockFormat_QVICIFLocale(self,*args): return 0
    def q_RequestGetSpeedUnit_QVICIFLocale(self,*args): return 1
    def q_GetInstance_QVICIFCarStat(self,*args): return 0x7013
    def q_Initialize_QVICIFCarStat(self,*args): return 0

    def q_AddEventCallback_QVICIFCarStat(self,obj,listener,*args):
        assert obj==0x7013 and not getattr(self,'listener',0)
        self.listener=listener
        print('TEST: listener added')
        return 1

    def q_DeleteEventCallback_QVICIFCarStat(self,obj,listener,*args):
        assert obj==0x7013 and listener==self.listener
        self.listener=0
        print('TEST: listener removed')
        return 1

    def q_RequestNotificationSetCarStat_QVICIFCarStat(self,obj,enabled,*args):
        assert self.listener and obj==0x7013
        if enabled:
            self.todo.append((self.r32(self.r32(self.listener)+12),self.listener,1234567,7654321,(37<<16)|148))
        return 0

    def q_setProperty_QObject(self,o,name,v,*args):
        result = super().q_setProperty_QObject(o,name,v,*args)
        if self.cstr(name) in (b'usbStatus',b'eventLibrary',b'syncState',b'syncError'):
            key = self.cstr(name).decode()
            code = struct.unpack('<i',struct.pack('<I',self.props[key]))[0]
            print('TEST:',key,code)
            if key=='usbStatus':
                if code==-1:
                    (self.root/'UH1').mkdir()
                    (self.root/'UH2').mkdir()
                elif code==-2:
                    (self.root/'UH2').rmdir()
                    self.short_write=True
                elif code==-3:
                    self.short_write=False
        if self.cstr(name)==b'tripStatus':
            code = self.props['tripStatus']
            if code == 1:
                assert self.props['rawFuel'] == 60+self.reads
                assert self.props['rawMean']==43 and self.props['rawRange']==337 and self.props['rawSpeed']==51
                assert self.props['fuelUnit']==self.props['speedUnit']==self.props['rangeUnit']==0
            print('TEST: status',struct.unpack('<i',struct.pack('<I',code))[0])
        return result

sim.TileSim=TripSim
sim.main()
