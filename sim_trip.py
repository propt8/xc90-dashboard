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
        if self.cstr(signal) != b'2readTrip()':
            return super().q_connect_QObject(ret,sender,signal,recv,slot,how,*args)
        slots,call = self.slots(recv)
        assert self.cstr(slot)==b'1onTrip()'
        self.links['readTrip'] = recv,call,slots['onTrip()']
        self.w32(ret,1)
        return ret

    def q_GetInstance_QVICIFCarSignal(self,*args):
        print('TEST: instance')
        return 0x7011

    def q_Initialize_QVICIFCarSignal(self,obj,*args):
        assert obj == 0x7011
        print('TEST: init')
        return 0

    def q_GetInfo_QVICIFCarSignal(self,obj,output,*args):
        assert obj == 0x7011
        self.reads = getattr(self,'reads',0)+1
        print('TEST: read',self.reads)
        if self.reads < 3:
            self.wr(output,struct.pack('<10i',0,0,0,0,0,0,43,51,60+self.reads,337))
        else:
            self.wr(output,bytes(12))  # inconsistent record
        return output

    def q_setProperty_QObject(self,o,name,v,*args):
        result = super().q_setProperty_QObject(o,name,v,*args)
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
