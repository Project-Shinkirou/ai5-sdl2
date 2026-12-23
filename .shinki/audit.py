"""Audit upstream registered dispatch slots, retaining explicit NULLs and overrides."""
import csv,re
from pathlib import Path
headers='\n'.join(Path('include',f).read_text(encoding="utf8") for f in ('vm.h','classics.h'))
headers=headers.replace('\\\n',' ')
defines=dict(re.findall(r'^#define ((?:DEFAULT|CLASSICS)_\w+_OP)\s+(.+)$',headers,re.M))
paths=['yuno','aishimai','doukyuusei','doukyuusei2','kakyuusei','isaku/isaku','shuusaku/shuusaku']
with Path('.shinki/dispatch.csv').open('w',newline='') as out:
 w=csv.writer(out,lineterminator='\n')
 w.writerow(['profile','dispatch','slot','upstream_handler','sample'])
 for name in paths:
  src=Path('src',name+'.c').read_text(encoding="utf8")
  for table,body in re.findall(r'\.(expr_op|stmt_op|sys|util)\s*=\s*\{([^}]+)\}',src):
   for _ in range(3):
    for key,value in defines.items():body=body.replace(key,value)
   slots={}
   for op,handler in re.findall(r'\[([^\]]+)\]\s*=\s*&?(\w+)',body):
    slots[int(op,0) if op.isdigit() or op.startswith('0x') else op]=handler
   for op,handler in slots.items():
    w.writerow([name.split('/')[-1],table,op,handler,'untested'])
   print(name,table,len(slots))
