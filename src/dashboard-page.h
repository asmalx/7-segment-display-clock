#pragma once

#include <pgmspace.h>

/*
The start page in station mode (http://clock.local). It shows the data of
/api/status and refreshes it every 5 seconds. The charts are the 24-hour
sensor history.
*/
static const char DASHBOARD_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Clock</title>
<style>
body{font-family:sans-serif;max-width:36em;margin:1em auto;padding:0 1em;color:#222}
h1{font-size:3em;margin:.2em 0;font-variant-numeric:tabular-nums}
table{border-collapse:collapse;width:100%}td{padding:.25em .5em;border-bottom:1px solid #ddd}
td:first-child{color:#666;width:45%}
.chart{margin:.5em 0 1em}.chart b{font-weight:normal;color:#666}
svg{width:100%;height:70px;background:#f6f6f6}polyline{fill:none;stroke:#c33;stroke-width:1.5}
nav a{margin-right:1em}
</style></head><body>
<h1 id="time">--:--</h1>
<table>
<tr><td>Temperature</td><td id="t">--</td></tr>
<tr><td>Humidity</td><td id="h">--</td></tr>
<tr><td>Pressure</td><td id="p">--</td></tr>
<tr><td>Outside</td><td id="o">--</td></tr>
<tr><td>Time source</td><td id="src">--</td></tr>
<tr><td>Last NTP sync</td><td id="sync">--</td></tr>
<tr><td>Clock drift</td><td id="drift">--</td></tr>
<tr><td>Wi-Fi signal</td><td id="rssi">--</td></tr>
<tr><td>Uptime</td><td id="up">--</td></tr>
</table>
<h3>Last 24 hours</h3>
<div class="chart"><b id="ct">Temperature</b><svg id="gt" viewBox="0 0 300 70" preserveAspectRatio="none"></svg></div>
<div class="chart"><b id="ch">Humidity</b><svg id="gh" viewBox="0 0 300 70" preserveAspectRatio="none"></svg></div>
<div class="chart"><b id="cp">Pressure</b><svg id="gp" viewBox="0 0 300 70" preserveAspectRatio="none"></svg></div>
<nav><a href="/configure">Settings</a><a href="/status">Log</a><a href="/update">Firmware update</a></nav>
<p><small>Outdoor weather data by <a href="https://open-meteo.com/">Open-Meteo.com</a> (CC BY 4.0)</small></p>
<script>
function $(i){return document.getElementById(i)}
function v(x,d,u){return x===null?'--':x.toFixed(d)+u}
function chart(id,label,vals,d,u,cap){
 var n=vals.length,pts=[],min=1e9,max=-1e9;
 vals.forEach(function(x){if(x!==null){min=Math.min(min,x);max=Math.max(max,x)}});
 if(min>max){$(id).innerHTML='';$(cap).textContent=label+': no data yet';return}
 var span=Math.max(max-min,1e-3);
 vals.forEach(function(x,i){if(x!==null)pts.push((n>1?i*300/(n-1):150).toFixed(1)+','+(65-(x-min)*60/span).toFixed(1))});
 $(id).innerHTML='<polyline points="'+pts.join(' ')+'"/>';
 $(cap).textContent=label+': '+min.toFixed(d)+' to '+max.toFixed(d)+u;
}
function wmo(c){return c==0?'clear':c<=2?'partly cloudy':c==3?'overcast':c<=48?'fog':c<=57?'drizzle':c<=67?'rain':c<=77?'snow':c<=82?'rain showers':c<=86?'snow showers':'thunderstorm'}
function dur(s){var d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return(d?d+' d ':'')+h+' h '+m+' min'}
function load(){fetch('/api/status').then(function(r){return r.json()}).then(function(s){
 $('time').textContent=s.time||'--:--';
 $('t').textContent=v(s.temperature,1,' °C');$('h').textContent=v(s.humidity,0,' %');$('p').textContent=v(s.pressure,0,' hPa');
 $('o').textContent=s.outdoor?v(s.outdoor.temperature,1,' °C')+', '+wmo(s.outdoor.code)+' ('+s.outdoor.ageMin+' min ago)':'--';
 $('src').textContent=s.timeSource;
 $('sync').textContent=s.lastSyncMin===null?'never':s.lastSyncMin+' min ago';
 $('drift').textContent=s.driftPpm.toFixed(1)+' ppm'+(s.driftMeasured?' (measured)':' (stored)');
 $('rssi').textContent=s.rssi+' dBm';$('up').textContent=dur(s.uptime);
 chart('gt','Temperature',s.history.t,1,' °C','ct');chart('gh','Humidity',s.history.h,0,' %','ch');chart('gp','Pressure',s.history.p,0,' hPa','cp');
}).catch(function(){$('time').textContent='offline'})}
load();setInterval(load,5000);
</script></body></html>)HTML";
