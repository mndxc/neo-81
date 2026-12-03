"""Print the comma-separated references of a board's fitted parts (not excluded from the BOM),
for kicad-cli's --component-filter. Pads-only footprints such as unfitted headers drop out."""
import re
import sys

s = open(sys.argv[1]).read()
refs = []
for fp in re.split(r"\n\t\(footprint ", s)[1:]:
    ref = re.search(r'\(property "Reference" "([^"]+)"', fp).group(1)
    attr = re.search(r"\(attr([^)]*)\)", fp)
    if attr and ("exclude_from_bom" in attr.group(1) or "dnp" in attr.group(1)):
        continue
    refs.append(ref)
print(",".join(refs))
