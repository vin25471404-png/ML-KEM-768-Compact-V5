"""Recompute benchmarks and reconcile the interrupted acquisition from packaged records."""
from pathlib import Path
import csv,json,re,statistics as st
from collections import defaultdict
P=Path(__file__).resolve().parents[1];E=P/'EVIDENCE'; B=P/'ADDITIONAL-EXPERIMENTS/H15'
def rows(p):
    with p.open(encoding='utf-8-sig',newline='') as f:return list(csv.DictReader(f))
def write(name,data):
    (E/name).write_text(json.dumps(data,indent=2),encoding='utf8')
def reconcile():
    label='A-02-V5'
    lines=(B/'runs'/label/'uart.txt').read_text(encoding='utf8').splitlines()
    messages=[(i+1,*map(int,l.split(',')[1:])) for i,l in enumerate(lines) if l.startswith('PROBE_MQTT_MESSAGE,')]
    ticks=[(i+1,l.split(',')) for i,l in enumerate(lines) if l.startswith('PROBE_TICK,')]
    pos,t=ticks[-1];actual=rows(B/'analysis'/label/'mqtt.csv');telemetry=rows(B/'analysis'/label/'runtime.csv')[-1]
    assert [(n,v) for _,n,v in messages]==[(int(r['seq']),int(r['rtt_us'])) for r in actual]
    assert [n for _,n,_ in messages]==list(range(1,905))
    assert int(telemetry['mqtt_received'])==int(t[13])==int(t[12])==894
    assert [n for i,n,_ in messages if i>pos]==list(range(895,905))
    assert not any(l.startswith('PROBE_END,') for l in lines)
    write('interrupted-sequence.json',dict(run=label,status='INCOMPLETE',last_tick_line=pos,last_tick_elapsed_s=int(t[1]),last_tick_sent=int(t[12]),last_tick_echoes=int(t[13]),rtt_rows=len(actual),distinct=len(set(n for _,n,_ in messages)),first_seq=1,last_seq=904,final_device_sent_count=None,tail_after_tick=[dict(line=i,seq=n,rtt_us=v) for i,n,v in messages if i>pos],has_end=False))
    raw=rows(E/'isolated/raw.csv');mem=rows(E/'isolated/memory-raw.csv')
    boots=defaultdict(list);peaks=defaultdict(list)
    for r in raw:boots[r['case'],r['implementation'],r['operation'],r['boot']].append(int(r['elapsed_us']))
    for r in mem:peaks[r['case'],r['implementation'],r['operation'],r['boot']].append(int(r['peak_stack_B']))
    assert len(raw)==37440
    pairs={k:st.median(v) for k,v in boots.items()}
    points=[dict(case=c,impl=i,operation=o,boot=b,median_us=v,peak_B=max(peaks[c,i,o,b])) for (c,i,o,b),v in pairs.items() if (c,i,o,b) in peaks]
    write('boot-design-points.json',points)
    data=rows(B/'analysis/runs.csv');ids=['A-01-V4','A-02-V5-repeat02','B-02-V4','B-01-V5']
    cohort=[next(x for x in data if x['label']==k) for k in ids]
    for r in cohort:
        assert r['status']=='PASS' and r['count_validation']=='True'
        assert int(r['worker_peak_B'])==int(r['stack_reserved_B'])-int(r['remaining_B'])
    assert all(r['status']=='PASS' for r in cohort)
    assert len(set(r['usb_boots'] for r in data))==1 and len(data)==11
    write('scope-arithmetic.json',{'A_peak_change_B':3772-2276,'A_percent':100*(3772-2276)/3772,'B_reservation_change_B':4096-2560,'B_percent':100*(4096-2560)/4096,'B_margin_headroom_B':280-256,'fresh_percent':100*(3476-2128)/3476,'incomplete_in_primary':False})
if __name__=='__main__':reconcile()
