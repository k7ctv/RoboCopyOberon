"""Best-effort text extraction from BlackBox .odc documents (latin-1 and UTF-16 runs)."""
import re,sys
def text(b):
    # short pieces are latin-1 with CR line ends; long pieces are UTF-16LE
    runs=[(m.start(),m.group().decode('latin-1')) for m in re.finditer(rb'[\t\r\x20-\x7e\xa0-\xff]{12,}',b)]
    return '\n'.join(t.replace('\r','\n') for _,t in runs)
if __name__=='__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    for f in sys.argv[1:]: print('=====',f); print(text(open(f,'rb').read()))
