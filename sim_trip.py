"""Add readTrip() and a fixed test record to the pinned window simulator, in memory only."""
import importlib.util
import struct
import sys

file = sys.argv.pop(1)
spec = importlib.util.spec_from_file_location('dashboard_sim',file)
sim = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sim)

class TripSim(sim.TileSim):
    def q_RequestStreamConnection_QVICIFStreamCore(self,this,url,*args):
        # Simulate the unit refusing a request. Never contact an actual inbox.
        dest=self.rd(self.r32(url),self.r32(url+4))
        assert dest.endswith(b'.webhook.cool:443/')
        print('TEST: refused outgoing HTTPS')
        return 0

    def q_0APS_UserDataSetting(self,this,*args):
        assert not getattr(self,'settings',0) and this%8==0
        self.settings=this
        self.apsReads=getattr(self,'apsReads',0)+1
        return super().q_0APS_UserDataSetting(this,*args)

    def q_1APS_UserDataSetting(self,this,*args):
        assert self.settings==this
        self.settings=0
        print('TEST: APS closed')
        return 0

    def q_GetAvgFuelConsumption_APS_UserDataSetting(self,this,*args):
        assert this==self.settings
        return 97

    def q_GetCurrentFuelConsumption_APS_UserDataSetting(self,this,*args):
        assert this==self.settings
        return (0,90,506)[min(self.apsReads-1,2)]

    def q_GetFuelConsumptionUnit_APS_UserDataSetting(self,this,*args):
        assert this==self.settings
        return 0xab00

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
        if self.reads != 3:
            self.wr(output,struct.pack('<10i',1,0x03020100,4,0,0,0,0,51,0,337))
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
        key = self.cstr(name).decode()
        if key in ('apsStatus','apsCurrent','apsAverage','syncState','syncError','reading','sendingCount'):
            code=struct.unpack('<i',struct.pack('<I',self.props[key]))[0]
            print('TEST:',key,code)
        return result

sim.TileSim=TripSim
sim.main()
