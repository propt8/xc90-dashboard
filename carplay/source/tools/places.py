"""Convert the LHMT /v1/places response into a local weather index."""
import json,re,sys
from pathlib import Path
places=json.loads(Path(sys.argv[1]).read_text())
with Path("src/xc90/places.inc").open("w") as out:
    print("// LHMT api.meteo.lt/v1/places, CC BY-SA 4.0. See NOTICE.txt",file=out)
    for p in places:
        if p['countryCode']!='LT': continue
        c=p['coordinates']
        assert re.fullmatch('[a-z0-9-]{1,48}',p['code'])
        print('{%d,%d,"%s"},'%(round(c['longitude']*10000),round(c['latitude']*10000),p['code']),file=out)
