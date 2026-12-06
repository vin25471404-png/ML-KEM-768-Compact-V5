"""Check table inputs, published numerical values and final PDF structure."""
from decimal import Decimal, ROUND_HALF_UP
import json, re, sys
from math import isclose
from collections import defaultdict
from statistics import median
from evidence import P, E, B, rows, reconcile

def rounded(v,dp=3):
    return f'{Decimal(str(v)).quantize(Decimal(1).scaleb(-dp),rounding=ROUND_HALF_UP):.{dp}f}'
def source_table(tex,key):
    t=tex.split('\\label{'+key+'}',1)[1].split('\\end{table',1)[0]
    return {re.sub(r'\s+','',l).replace(r'\bottomrule','').replace(r'\midrule','') for l in t.splitlines() if '&' in l}
def fmt(*cols):
    return '&'.join(str(x).replace(' ','') for x in cols)+r'\\'
def check_iot_records(run, reported_stats):
    folder=B/'analysis'/run['label']
    signals=defaultdict(list)
    for sample in rows(folder/'kem.csv'):
        for field in ('cycles','elapsed_us'):
            signals[sample['operation'],field].append(int(sample[field]))
    for sample in rows(folder/'mqtt.csv'):
        signals['MQTT','rtt'].append(int(sample['rtt_us']))
    for sample in rows(folder/'sensor.csv'):
        if sample['jitter_us']:
            for field in ('wake_interval_us','record_interval_us','jitter_us'):
                signals['Sensor',field].append(int(sample[field]))
            signals['Sensor','abs_jitter_us'].append(abs(int(sample['jitter_us'])))
    for (op,metric),values in signals.items():
        values.sort()
        expected=reported_stats[run['label'],op,metric]
        assert len(values)==int(expected['n'])
        for stat,fraction in [('min',0),('median',.5),('p95',.95),('p99',.99),('max',1)]:
            index=fraction*(len(values)-1)
            lower=int(index)
            upper=min(lower+1,len(values)-1)
            result=values[lower]+(index-lower)*(values[upper]-values[lower])
            assert isclose(result,float(expected[stat]),rel_tol=1e-12,abs_tol=1e-7),(run['label'],op,metric,stat)
    snapshots=rows(folder/'runtime.csv')
    for field,key in [('free_heap_B','min_sampled_heap_B'),('heap_lowwater_sum_B','min_region_lowwater_sum_B')]:
        assert min(int(r[field]) for r in snapshots)==int(run[key])
    return len(signals)
def main(pdf_path):
    import pypdfium2 as pdf
    reconcile()
    tex=(P/'Compact-V5-IoTJ-Final.tex').read_text(encoding='utf8')
    summary={r['label']:r for r in rows(B/'analysis/runs.csv')}
    stats={(r['label'],r['operation'],r['metric']):r for r in rows(B/'analysis/statistics.csv')}
    series_count=0
    for sc,core,label in [('A','V4','A-01-V4'),('A','V5','A-02-V5-repeat02'),('B','V4','B-02-V4'),('B','V5','B-01-V5')]:
        r=summary[label]
        series_count+=check_iot_records(r,stats)
        assert r['status']=='PASS' and r['count_validation']=='True' and r['echo_rows']==r['sent']
        assert all(int(r[k])==0 for k in ('errors','allocations','frees','kem_drops','sensor_drops','unexpected_resets_observed'))
        meta=[r[k] for k in ('actual_s','stack_reserved_B','worker_peak_B','remaining_B','min_sampled_heap_B')]
        assert fmt(sc,core,*meta,r['echo_rows']+'/'+r['sent']) in source_table(tex,'tab:iot')
        numbers=[rounded(Decimal(stats[label,op,kind][st])/1000) for op,kind in [('MQTT','rtt'),('Sensor','wake_interval_us')] for st in ('min','median','p95','p99','max')]
        assert fmt(sc,core,*numbers) in source_table(tex,'tab:iot'),(sc,core,numbers)
    for r in rows(E/'MEMORY-BUDGET-RESULTS.csv'):
        if r['case'] in ('V4-control','V5-control') and r['implementation_id']=='0':
            assert r['repeated_successes']=='3'
            assert fmt(r['case'][:2],r['minimum_successful_reserved_B'],r['minimum_margin_at_minimum_B'],r['recommended_reserved_B']) in source_table(tex,'tab:sweep')
    mem=rows(E/'isolated/memory-raw.csv')
    ops=['keygen','encaps','decaps','modified']
    def peak(case,impl,op):
        return max(int(r['peak_stack_B']) for r in mem if r['case']==case and r['implementation']==impl and r['operation']==op)
    for title,case,impl in [('V4','V4-control','V4'),('Recompute','recompute','recompute'),('V5','V5-control','V5'),('Shared cache','shared-cache','shared-cache'),('Rolled Keccak','rolled','rolled')]:
        assert fmt(title,*[peak(case,impl,op) for op in ops]) in source_table(tex,'tab:peaks')
    comparisons=rows(E/'isolated/per-boot-comparison.csv')
    for title,case,impl in [('PQClean','V5-control','PQClean'),('No-heap','V5-no-heap','PQClean-no-heap'),('Native','V5-native','mlkem-native'),('c-embedded','V5-embedded','c-embedded-adapted')]:
        peaks=[f'{peak(case,"V5",op)}/{peak(case,impl,op)}' for op in ops[1:3]]
        rates=[median(float(r['change_pct']) for r in comparisons if r['case']==case and r['operation']==op) for op in ops[:3]]
        assert fmt(title,*peaks,'$'+'/'.join(f'{v:+.2f}' for v in rates)+'$') in source_table(tex,'tab:pairs')
    vals=rows(E/'schedule/SUMMARY.csv')
    comps=rows(E/'schedule/COMPARISON.csv')
    for name,op in zip(('KeyGen','Encaps','Decaps','Modified'),ops):
        raw=[next(r['median_of_boot_median_cycles'] for r in vals if r['label']==mode and r['operation']==op) for mode in ('ALT9','ALT12','ASC12')]
        d=next(r for r in comps if r['candidate']=='ALT9' and r['reference']=='ALT12' and r['operation']==op)
        interval='--'.join(rounded(d[key]) for key in ('min_boot_percent_saved','max_boot_percent_saved'))
        assert fmt(name,*[rounded(v,0) for v in raw],interval) in source_table(tex,'tab:schedule')
    doc=pdf.PdfDocument(str(pdf_path))
    assert len(doc)==7
    pages=[page.get_textpage().get_text_range() for page in doc]
    raw_text='\n'.join(pages)
    assert 'here.study' not in raw_text and '[?]' not in raw_text
    assert all(f'[{i}]' in pages[-1] for i in range(1,17))
    assert all(x in raw_text for x in ('3,476','2,128','39.66','113.250','37.5','8.74','7.32','280'))
    a=tex.split('\\begin{abstract}')[1].split('\\end{abstract}')[0].strip()
    words=len(a.split())
    assert 150<=words<=250 and '\n\n' not in a and 'cite{' not in a
    report={'pages':len(doc),'abstract_words':words,'figure_count':tex.count(r'\label{fig:'),'table_count':tex.count(r'\label{tab:'),'algorithm_count':tex.count(r'\textbf{Algorithm '),'references':16,'full_run_series_recalculated':series_count,'verified_sources':['IoT per-event CSV counts and five order statistics per series','sampled minima in heap telemetry','task-reservation sweep','IoT table metadata and percentiles','design points stack','paired stack and paired cycle percentages','same-image scheduling counts and ranges','incomplete MQTT sequences']}
    (E/'manuscript-qa.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(report)
if __name__=='__main__':main(sys.argv[1])
