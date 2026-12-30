.pragma library

function timestamp(s) {
    var m=/^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2}):(\d{2})$/.exec(s)
    return m ? Date.UTC(+m[1],+m[2]-1,+m[3],+m[4],+m[5],+m[6]) : NaN
}
function localHour(time) {
    // Vilnius, including cars with the head unit configured in another time zone.
    var year=new Date(time).getUTCFullYear()
    function lastSunday(month) {
        var last=Date.UTC(year,month,0,1)
        return last-new Date(last).getUTCDay()*86400000
    }
    var offset=time>=lastSunday(3) && time<lastSunday(10) ? 3 : 2
    var h=(new Date(time).getUTCHours()+offset)%24
    return (h<10?"0":"")+h+":00"
}
function read(json,now) {
    if(!json) return []
    var data
    try { data=JSON.parse(json) } catch(e) { return [] }
    if(!data || !data.place || !data.place.name || !data.place.code || data.forecastType!=="long-term" ||
            !Array.isArray(data.forecastTimestamps)) return []
    var age=now-timestamp(data.forecastCreationTimeUtc)
    if(!isFinite(age) || age < -300000 || age > 21600000) return []
    var start=Math.floor(now/3600000)*3600000
    var rows=[]
    for(var i=0;i<data.forecastTimestamps.length;i++) {
        var r=data.forecastTimestamps[i]
        if(!r) continue
        var t=timestamp(r.forecastTimeUtc), temp=r.airTemperature
        if(!rows.length && t===start+3600000) start=t
        if(t!==start+rows.length*3600000 || typeof temp!=="number" || temp < -60 || temp > 60) continue
        rows.push({name:data.place.name,sun:r.conditionCode==="clear" || r.conditionCode==="partly-cloudy" || r.conditionCode==="cloudy-with-sunny-intervals", cloud:r.conditionCode!=="clear",hour:localHour(t),temperature:Math.round(temp)+"°",
                   wind:typeof r.windSpeed==="number"?Math.round(r.windSpeed)+" m/s":"—",
                   rain:typeof r.totalPrecipitation==="number"?String(r.totalPrecipitation).replace(".",",")+" mm":"—"})
        if(rows.length===5) break
    }
    return rows
}
