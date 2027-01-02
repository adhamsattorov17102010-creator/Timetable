from pathlib import Path
import re,json,base64,shutil
names={'public':('Timetable-2.2','Timetable-1.0','2.2')}
def packed(x):return json.dumps(x,ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
def replaceonce(s,old,new):
 assert s.count(old)==1,(old[:79],s.count(old))
 return s.replace(old,new)
