import csv,re
from pathlib import Path
root=Path(__file__).resolve().parent
entries=dict(re.findall(r'/\* (0043[0-9a-f]{4}) (\w+) \*/',(root/'late.c').read_text()))
checks='606a 6b5b 6d18 6e3a 6e8f 66ae 66fb 6d2a 6d57 6d83 6db2 7e89 7ed3 7f25 7f6f 7f8a 91f6 9210 924a 92b5 9af4 9d1a 9d1f 9dcb'.split()
with (root/'map.tsv').open('w') as out:
    print('address\tlisting_name\tmodule\troutine\tevidence',file=out)
    for row in csv.DictReader((root/'../../coverage.tsv').open(),delimiter='\t'):
        address=row['address']
        if address not in entries:continue
        if address[4:] in checks:
            scope='256 retail calls compared on selected inputs'
        elif '004393d8'<=address<='00439c48':
            scope='Arithmetic or exception model, excludes x87 state and traps'
        else:
            scope='C state and callback model, see late README for limits'
        print(address,row['listing_name'],'recovery/late/late',entries[address],scope,sep='\t',file=out)
