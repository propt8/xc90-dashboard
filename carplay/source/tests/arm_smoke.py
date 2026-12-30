"""Boot the ARM view with simulated Qt, receiver metadata and trip readings. No external traffic.
Run in an offline container with the sensus-slint simulator mounted at /slint.
"""
import importlib.util
import sys, struct
from pathlib import Path
path=Path("/slint/sim/ihu-tile-sim.py")
sys.path.insert(0,str(path.parent))
spec=importlib.util.spec_from_file_location('tile',path)
tile=importlib.util.module_from_spec(spec)
spec.loader.exec_module(tile)

class Window(tile.TileSim):
    def CreateFileMappingW(self,file,sa,access,hi,size,name,*args):
        assert self.wstr(name)=='XC90CarPlayArea60' and size>0x200000
        self.area=self.alloc(size)
        # shared::Area up to check::Status. No simulated video or audio buffers.
        self.guide=self.area+0x200000+4*(6+3+64+1+8)
        self.status=self.guide+20
        self.saw_live=False
        self.saw_permit=False
        self.started=None
        return 0x500
    def MapViewOfFile(self,h,*args):
        assert h==0x500
        return self.area
    def CeSetThreadPriority(self,*args): return 1
    def CreateThread(self,*args):
        # Thread handles only. Media workers run in the separate desktop suite.
        import io
        return self.handle(io.BytesIO())
    def q_hide_QWindow(self,*args):
        if self.props.get('playing'):
            assert self.props['tripRange']==337 and self.props['apsCurrent']==90
            assert self.props['tripSync']==4
            assert self.props['hudSync']==5, self.props.get('hudSync')
            print("ARM: expired HUD report retry independent of trip failure")
            assert self.props['hudReading']==5 and self.saw_live,(self.props.get('hudReading'),self.saw_live,self.started,self.r32(self.guide),self.r32(self.guide+4))
            expected=(self.root/"HDD3/Qt/0x000000CA/data/hud-auto").exists()
            assert bool(self.props.get('autoHud'))==expected and self.saw_permit==expected
            print("ARM: restored Auto HUD",expected,"issued permit",self.saw_permit)
            print("ARM: live guidance expired independently of the receiver")
            if self.o.gps and not self.o.gps_refuses:
                assert self.props['locationState']==3
            print("ARM: vehicle values and offline status verified")
        return super().q_hide_QWindow(*args)
    def GetTickCount(self,*args):
        ms=super().GetTickCount(*args)
        if hasattr(self,"status"):
            if self.started is None: self.started=ms
            # The receiver starts after shared memory initialization, emits one turn, then freezes.
            if ms-self.started<200:
                self.wr(self.guide,struct.pack("<2I",(400<<8)|(12<<4)|6,self.started))
            if self.props.get('hudReading')==102598:
                self.saw_live=True
                if self.r32(self.guide+8)==1:self.saw_permit=True
            self.wr(self.status,struct.pack("<4I",0x36504353,1,ms,5))
            self.w32(self.status+27*4,1)
        return ms
    def q_GetInstance_QVICIFCarSignal(self,*args): return 0x7011
    def q_Initialize_QVICIFCarSignal(self,*args): return 0
    def q_GetInfo_QVICIFCarSignal(self,obj,output,*args):
        assert obj==0x7011
        self.wr(output,struct.pack("<10i",1,0,0,0,0,0,0,0,0,337))
        return output
    def q_GetCurrentFuelConsumption_APS_UserDataSetting(self,*args): return 90
    def q_GetAvgFuelConsumption_APS_UserDataSetting(self,*args): return 97
    def q_GetFuelConsumptionUnit_APS_UserDataSetting(self,*args): return 0
    def q_RequestStreamConnection_QVICIFStreamCore(self,this,url,*args):
        assert self.rd(self.r32(url),self.r32(url+4)) in (b"https://bold-dog-59.webhook.cool:443/", b"https://api.meteo.lt:443/")
        print("ARM: refused outbound request to expected endpoint")
        return 0
    def q_installEventFilter_QObject(self,view,listener,*args):
        assert self.view==view and listener
        return 0   # no physical key input during this test
    def q_connect_QObject(self,ret,sender,signal,receiver,slot,how,*args):
        if self.cstr(signal)!=b'2probe(int)':
            return super().q_connect_QObject(ret,sender,signal,receiver,slot,how,*args)
        assert sender==self.root_item and self.cstr(slot)==b'1onProbe(int)'
        slots,call=self.slots(receiver)
        self.links['probe']=(receiver,call,slots['onProbe(int)'])
        self.w32(ret,1)
        return ret
    def q_setProperty_QObject(self,o,name,v,*args):
        rc=super().q_setProperty_QObject(o,name,v,*args)
        if self.cstr(name)==b'full' and self.props['full']:
            assert self.props['placeWidth']==748 and self.props['placeHeight']==856
        if self.cstr(name)==b'stripHeight' and self.props['full']:
            assert self.props['stripHeight']==48
            print('ARM: full screen reserved 48 px')
        if self.cstr(name) in (b"locationState",b"tripRange",b"apsCurrent",b"tripSync",b"playing"):
            key=self.cstr(name).decode()
            print("ARM:",key,self.props[key])
        return rc

tile.TileSim=Window
tile.main()
