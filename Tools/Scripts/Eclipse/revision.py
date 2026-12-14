import os
for script in ('palette.py','grove.py','room.py'):
    path=os.path.join(os.path.dirname(__file__),script)
    exec(compile(open(path,encoding='utf-8-sig').read(),path,'exec'),{'__file__':path,'__name__':'__main__'})
