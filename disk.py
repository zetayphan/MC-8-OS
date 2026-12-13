from pathlib import Path
p=Path('build/MC8_X3_Data.img')
p.parent.mkdir(exist_ok=True)
with p.open('xb') as f:
    f.write(b'MC8-DATA-X3\0')
    f.truncate(4*1024*1024)
