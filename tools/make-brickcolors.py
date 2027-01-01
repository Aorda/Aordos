"""Makes firmware/aordos/src/engine/objects/brickcolors_data.h from Roblox's colour table (tools/roblox-levels/BrickColor.yaml)."""
import os, re
here = os.path.dirname(os.path.abspath(__file__))
text = open(os.path.join(here, 'roblox-levels', 'BrickColor.yaml'), encoding='utf8').read()
found = {}
for row in re.split(r'<tr>', text):
    cells = re.findall(r'<td>(.*?)</td>', row, re.S)
    if len(cells) < 5: continue
    number = re.search(r'\d+', re.sub('<[^>]+>', '', cells[2])); rgb = re.search(r'<code>(\d+), (\d+), (\d+)</code>', row)
    name = re.sub('<[^>]+>', '', cells[1]).strip()
    palette = re.sub('<[^>]+>', '', cells[3]).strip()
    if number and rgb and name: found[int(number.group())] = (name.replace('"', ''), [int(v) for v in rgb.groups()], int(palette) if palette.isdigit() else -1)
with open(os.path.join(here, '..', 'firmware', 'aordos', 'src', 'engine', 'objects', 'brickcolors_data.h'), 'w', newline='\n') as out:
    out.write("// Made by tools/make-brickcolors.py from Roblox's creator-docs (CC BY 4.0, (c) Roblox Corporation). Do not edit.\n")
    out.write('static const BrickColor BRICK_COLORS[] = {\n')
    for number in sorted(found): name, c, p = found[number]; out.write('  { %d, %d, { %d, %d, %d }, "%s" },\n' % (number, p, c[0], c[1], c[2], name))
    out.write('};\n')
print(len(found), 'colours,', sum(1 for v in found.values() if v[2] >= 0), 'in the palette')
