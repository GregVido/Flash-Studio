"""Refresh both README charts using the verified AVM1 snapshot."""
import json
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent
MEDIA = HERE.parents[1] / 'docs' / 'media'


def chart(data, fr):
    total = data['members']
    matched = data['initialMatches'] + len(data['additional']) + len(data['descriptors'])
    host = len(data['hostServices'])
    gaps, unknown = len(data['differences']), len(data['unresolved'])
    if matched + gaps + unknown != total:
        raise ValueError('Incomplete AVM1 inventory')
    title = 'ActionScript 2 · AVM1'
    metrics = [
        ('Scénarios conformes' if fr else 'Matching scenarios', data['scenarios']),
        ('Instructions émises' if fr else 'Actions emitted', data['actions']),
        ('Tests multiversions' if fr else 'Version checks', data['versionChecks']),
    ]
    groups = [
        ('Lectures' if fr else 'Readings', matched - host, '#54e6cf'),
        ('Via l’hôte' if fr else 'Host services', host, '#91acff'),
        ('Écarts' if fr else 'Differences', gaps, '#ffb16e'),
        ('Indéterminés' if fr else 'Inconclusive', unknown, '#b9afff'),
    ]
    description = ' · '.join(f'{name} {n}' for name, n, *_ in metrics + groups)
    lines = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="354" viewBox="0 0 1120 354" role="img" aria-labelledby="title description">',
        f'<title id="title">{title}</title><desc id="description">{description}</desc>',
        '<rect width="1120" height="354" rx="22" fill="#0b1423"/>',
        '<g font-family="Segoe UI, system-ui, sans-serif">',
    ]

    def text(x, y, label, size=21, color='#afc3df', bold=False, anchor='start'):
        lines.append(f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-weight="{700 if bold else 500}" '
                     f'font-size="{size}" fill="{color}">{escape(str(label))}</text>')

    text(36, 54, title, 36, '#f2f6ff', True)
    text(1084, 51, 'Flash Player   ·   JavaScript   ·   WebAssembly', anchor='end')
    for index, (name, value) in enumerate(metrics):
        x = 36 + 355 * index
        lines.append(f'<rect x="{x}" y="80" width="338" height="108" rx="14" fill="#16263d"/>')
        text(x+21, 114, name)
        text(x+20, 169, value, 46, '#f2f6ff', True)
        if index == 2:
            text(x+316, 165, 'SWF ' + ' · '.join(map(str, data['versions'])), 18, anchor='end')
    text(36, 239, 'Catalogue API · types et présence' if fr else 'API catalogue · types and presence', 25, '#f2f6ff', True)
    text(1084, 239, f'{matched} / {total}', 26, '#54e6cf', True, 'end')
    x = 36
    for index, (name, count, color) in enumerate(groups):
        width = 1048 * count / total
        lines.append(f'<rect x="{x:.2f}" y="257" width="{width:.2f}" height="15" fill="{color}"/>')
        x += width
        lines.append(f'<circle cx="{44 + 263*index}" cy="309" r="7" fill="{color}"/>')
        text(64 + 263*index, 317, f'{count}  {name}', 22, '#f2f6ff')
    return '\n'.join(lines + ['</g></svg>', ''])


if __name__ == '__main__':
    data = json.loads((HERE / 'results.json').read_text(encoding='utf-8'))
    for lang in ('en', 'fr'):
        (MEDIA / f'avm1-coverage-{lang}.svg').write_text(chart(data, lang == 'fr'), encoding='utf-8', newline='\n')
