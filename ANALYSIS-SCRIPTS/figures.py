"""Vector figures from the supplied data. Run with Python, matplotlib and numpy."""
from evidence import P,E,B,rows,reconcile
from pathlib import Path
import json
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Rectangle
from matplotlib.ticker import MaxNLocator
reconcile()
F=P/'FIGURES'; F.mkdir(exist_ok=True)
teal='#006677';orange='#9b4316';gray='#526474';pale='#e5eff1'
plt.rcParams.update({'font.family':'DejaVu Sans','font.size':8,'axes.labelsize':8,'axes.titlesize':9,'xtick.labelsize':7.4,'ytick.labelsize':7.4,'legend.fontsize':7.4,'pdf.fonttype':42,'axes.spines.right':False,'axes.spines.top':False,'axes.linewidth':.6,'lines.linewidth':1.4})
def finish(fig,name):
    fig.savefig(F/(name+'.pdf'),bbox_inches='tight',pad_inches=.04)
    fig.savefig(F/(name+'.png'),bbox_inches='tight',pad_inches=.04,dpi=300)
    plt.close(fig)
def diagram(sz):
    fig,ax=plt.subplots(figsize=sz);ax.set(xlim=(0,1),ylim=(0,1));ax.axis('off');return fig,ax
def box(ax,x,y,w,h,s,face=pale):
    ax.add_patch(FancyBboxPatch((x,y),w,h,boxstyle='round,pad=0.006,rounding_size=0.012',facecolor=face,edgecolor=teal,lw=.75))
    ax.text(x+w/2,y+h/2,s,ha='center',va='center',fontsize=7.6)
def arrow(ax,x,y,xx,yy):
    ax.annotate('',xy=(xx,yy),xytext=(x,y),arrowprops={'arrowstyle':'->','lw':.95,'color':gray,'shrinkA':0,'shrinkB':0})
fig,ax=diagram((7.05,2.3))
for x,title,mid,tail in [(0.01,'KeyGen','Seed → noise → NTT','Stream A; accumulate and pack keys'),(.347,'Encaps','Check key\nDerive encryption coins','Encrypt rows; emit ciphertext and secret'),(.685,'Decaps / modified','Check key and decrypt\nDerive re-encryption coins','Re-encrypt and compare; select secret')]:
    box(ax,x,.76,.300,.16,title);box(ax,x,.49,.3,.15,mid,'white');arrow(ax,x+.15,.75,x+.15,.65)
    box(ax,x,.21,.30,.16,tail.replace('; ',';\n'),'white');arrow(ax,x+.15,.49,x+.15,.38)
ax.text(.5,.045,'Shared kernel: public matrix seed → SHAKE128 → accepted pairs → transform-domain accumulator',ha='center',va='center',fontsize=8,color=teal)
finish(fig,'architecture')
fig,axes=plt.subplots(1,2,figsize=(7.05,1.9),layout='constrained',gridspec_kw={'width_ratios':[1.1,1]})
a=axes[0];a.set(xlim=(0,6),ylim=(-.65,2.25));a.set_yticks([1.35,.35],['V4','V5']);a.set_xticks([]);a.set_title('(a) Live data during matrix accumulation',loc='left');a.spines[['left','bottom']].set_visible(False)
for y,seq in [(1.35,[('acc',1),('r0',1),('r1',1),('r2',1),('Aij',1),('XOF',.41)]),(.35,[('acc',1),('rj',1),('XOF',.41)])]:
    x=.05
    for label,width in seq:
        a.add_patch(Rectangle((x,y-.25),width,.5,facecolor=teal if label=='acc' else '#dfebed',edgecolor='white'));a.text(x+width/2,y,label,ha='center',va='center',fontsize=7,color='white' if label=='acc' else 'black');x+=width
a.text(.05,-.48,'One polynomial = 512 B; sponge = 208 B.',fontsize=7.4)
a=axes[1];a.axis('off');a.set_title('(b) One retained transform across rows',loc='left')
for j,t in enumerate(['u0      0   →   1   →   2','u1      2*  →   1   →   0','u2      0*  →   1   →   2',' v       2*  →   1   →   0']):
    a.text(.04,.83-j*.20,t,fontfamily='DejaVu Sans Mono',fontsize=8.4,color=teal if j else 'black')
a.text(.04,.01,'* reused at entry; 3 + 2 + 2 + 2 = 9.',fontsize=7.4)
finish(fig,'lifetime-schedule')
fig,ax=diagram((7.05,1.4))
box(ax,.01,.4,.24,.45,'Windows host\nMosquitto broker\nEthernet')
box(ax,.34,.4,.18,.45,'LAN access point\n2.4 GHz')
box(ax,.61,.32,.38,.59,'ESP32-C3 · 160 MHz\n20-ms sensor | 1-s MQTT publisher\n1-s KEM worker | UART collector task')
arrow(ax,.25,.68,.34,.68);arrow(ax,.34,.53,.25,.53);arrow(ax,.52,.68,.61,.68);arrow(ax,.61,.53,.52,.53)
ax.text(.50,.08,'Native USB → host UART capture: KEM samples, sensor wakes, echo events, runtime snapshots and end marker',ha='center',fontsize=7.2)
finish(fig,'setup')
points=json.loads((E/'boot-design-points.json').read_bytes());fig,ax=plt.subplots(figsize=(3.48,2.12),layout='constrained')
for case,impl,name,offset in [('V4-control','V4','V4',(-13,7)),('recompute','recompute','Recompute',(2,8)),('V5-control','V5','V5',(4,7)),('shared-cache','shared-cache','Shared cache',(4,-14)),('rolled','rolled','Rolled',(4,0))]:
    pts=[v for v in points if v['case']==case and v['operation']=='decaps' and v['impl']==impl]
    if not pts:
        pts=[v for v in points if v['case']==case and v['operation']=='decaps' and v['impl'].lower() not in ('pqclean','validation')][:3]
    assert len(pts)==3,(case,pts)
    for j,x in enumerate(pts):ax.scatter(x['peak_B'],x['median_us']/1000,s=[52,26,7][j],marker=['o','s','o'][j],facecolors='none' if j<2 else teal,edgecolors=[gray,orange,teal][j],zorder=4)
    ax.annotate(name,(pts[0]['peak_B'],pts[0]['median_us']/1000),xytext=offset,textcoords='offset points',fontsize=7)
ax.set(xlabel='Observed Decaps fresh-task peak (B)',ylabel='Boot median latency (ms)',xlim=(1800,3650),ylim=(7,39));ax.grid(alpha=.2);finish(fig,'design-points')
ids=['A-01-V4','A-02-V5-repeat02','B-02-V4','B-01-V5']; tags=['A · V4','A · V5','B · V4','B · V5'];rr={r['label']:r for r in rows(B/'analysis/runs.csv')}; mm={(r['label'],r['operation'],r['metric']):r for r in rows(B/'analysis/statistics.csv')}
fig,ax=plt.subplots(1,3,figsize=(7.05,2.0),layout='constrained')
x=np.arange(4);pk=np.array([int(rr[k]['worker_peak_B']) for k in ids]);margin=np.array([int(rr[k]['remaining_B']) for k in ids])
a=ax[0];a.bar(x,pk,color=teal,label='Peak');a.bar(x,margin,bottom=pk,color='#c3d6d9',label='Margin')
a.set(ylabel='Bytes',title='(a) Worker reservation');a.set_xticks(x,tags,rotation=32);a.legend(frameon=False,loc='lower center',facecolor='white',labelcolor='black',bbox_to_anchor=(.5,-.57),ncol=2,fontsize=7)
a=ax[1]
ops=['KeyGen','Encaps','Decaps','Modified Decaps']
for j,k in enumerate(ids):
    a.plot(range(4),[float(mm[k,op,'elapsed_us']['median'])/1000 for op in ops],color=teal if j%2 else orange,ls='--' if j>=2 else '-',marker=['o','s','+','x'][j],ms=4,label=tags[j])
a.set_xticks(range(4),['KG','Enc','Dec','Mod']);a.set(ylabel='Median (ms)',title='(b) KEM latency');a.legend(frameon=False,ncol=2,loc='lower center',bbox_to_anchor=(.5,-.57),fontsize=6.8)
a=ax[2]
for j,(key,name,col,mark) in enumerate([('min_sampled_heap_B','Sampled min',teal,'o'),('min_region_lowwater_sum_B','Region low sum',orange,'x')]):
    a.scatter(x,[int(rr[k][key])/1000 for k in ids],label=name,c=col,marker=mark)
a.set_xticks(x,tags,rotation=32);a.set(ylabel='Free heap (kB)',title='(c) Heap telemetry');a.legend(frameon=False,loc='lower center',bbox_to_anchor=(.5,-.57),fontsize=6.5)
finish(fig,'iot-budget')
fig,axes=plt.subplots(1,2,figsize=(7.05,2.05),layout='constrained')
for a,filename,var,scale,title in [(axes[0],'mqtt.csv','rtt_us',1000,'(a) MQTT round-trip time (ms)'),(axes[1],'sensor.csv','jitter_us',1000,'(b) Absolute sensor jitter (ms)')]:
    for j,k in enumerate(ids):
        vals=np.sort([abs(float(t[var]))/scale for t in rows(B/'analysis'/k/filename) if t[var]!=''])
        y=(np.arange(len(vals),0,-1))/len(vals)
        a.step(vals,y,where='pre',color=teal if j%2 else orange,ls=['-','-','--',':'][j],lw=1.1,label=tags[j])
    a.set_yscale('log');a.set_xscale('symlog',linthresh=.05 if filename=='sensor.csv' else 4)
    if filename=='sensor.csv':
        a.set_xlim(left=0);a.set_xticks([0,.05,.1,1],['0','0.05','0.1','1'])
    else:
        a.set_xlim(left=4);a.set_xticks([5,10,20,50,100],['5','10','20','50','100'])
    a.set(xlabel=title,ylabel='Fraction at or above');a.grid(alpha=.18);a.legend(frameon=False,ncol=2,fontsize=6.5)
finish(fig,'iot-distributions')
