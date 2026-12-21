# SPDX-FileCopyrightText: 2026 PIMHub LTDA
# SPDX-License-Identifier: GPL-2.0-or-later
"""Os ícones do PIMDrive na bandeja do Windows (pedido de 20/12/2026: "Quero que fique igual ao do Microsoft Defender"
› "O símbolo tem de ser o logo do PIMHub e não uma pasta" › "Pode aplicar"): o logo do PIMHub (o quadrado amarelo com
o hexágono azul) e, no canto de baixo à direita, o selo do estado (sincronizado, sincronizando, atenção, erro, pausado,
desconectado), separado do logo por um vão transparente (aparece bem na barra clara e na escura).

Gera theme/{colored,white,black}/state-*.svg (os que Theme::syncStateIcon usa na bandeja; o Qt desenha o SVG em 16,
32, 64, 128 e 256 px). colored é o padrão; white e black são os da opção "ícones monocromáticos" (barra escura e
clara). Uso: python3 admin/win/pimdrive/icones_da_bandeja.py (precisa do shapely: pip install shapely).
"""
import os

from shapely.geometry import LinearRing, Point, box
from shapely.ops import unary_union

AQUI = os.path.dirname(os.path.abspath(__file__))
TEMA = os.path.normpath(os.path.join(AQUI, '..', '..', '..', 'theme'))
AMARELO, AZUL = '#FFCB05', '#00274C'
CENTRO, VAO, SELO = (23.0, 23.0), 8.8, 7.2          # o selo no canto (em 32 x 32) e o vão em volta dele
ESCALA = SELO / 6.4                                  # os glifos foram desenhados num selo de raio 6,4

# o selo de cada estado: a cor e o glifo (desenhado em volta de 0,0, no selo de raio 6,4); {c} é a cor do glifo
ESTADOS = {
    'state-ok': ('#16A34A', '#FFFFFF', '<path d="M-3.2 0.2 L-1 2.4 L3.2 -2" fill="none" stroke="{c}" stroke-width="1.9" '
                                       'stroke-linecap="round" stroke-linejoin="round"/>'),
    'state-sync': ('#2563EB', '#FFFFFF', '<path d="M2.6 -0.8 A2.8 2.8 0 0 0 -2.4 -1.4 M-2.6 0.8 A2.8 2.8 0 0 0 2.4 1.4" '
                                         'fill="none" stroke="{c}" stroke-width="1.5" stroke-linecap="round"/>'
                                         '<path d="M-3.6 -2.8 L-2.4 -1.2 L-0.8 -2.2 M3.6 2.8 L2.4 1.2 L0.8 2.2" fill="none" '
                                         'stroke="{c}" stroke-width="1.3" stroke-linecap="round" stroke-linejoin="round"/>'),
    'state-warning': ('#EAB308', '#1F1F1F', '<path d="M0 -2.8 V0.6" fill="none" stroke="{c}" stroke-width="1.9" '
                                            'stroke-linecap="round"/><circle cx="0" cy="2.6" r="1" fill="{c}"/>'),
    'state-error': ('#DC2626', '#FFFFFF', '<path d="M-2.2 -2.2 L2.2 2.2 M2.2 -2.2 L-2.2 2.2" fill="none" stroke="{c}" '
                                          'stroke-width="1.9" stroke-linecap="round"/>'),
    'state-pause': ('#6B7280', '#FFFFFF', '<path d="M-1.3 -2.4 V2.4 M1.3 -2.4 V2.4" fill="none" stroke="{c}" '
                                          'stroke-width="1.7" stroke-linecap="round"/>'),
    'state-offline': ('#6B7280', '#FFFFFF', '<path d="M-2.6 0 H2.6" fill="none" stroke="{c}" stroke-width="1.9" '
                                            'stroke-linecap="round"/>'),
    'state-info': ('#2563EB', '#FFFFFF', '<path d="M0 -0.6 V2.8" fill="none" stroke="{c}" stroke-width="1.9" '
                                         'stroke-linecap="round"/><circle cx="0" cy="-2.6" r="1" fill="{c}"/>'),
}


def _caminho(geo):
    """O SVG path (regra evenodd) de um polígono do shapely, com os buracos."""
    partes = []
    for p in getattr(geo, 'geoms', [geo]):
        for anel in [p.exterior, *p.interiors]:
            pts = list(anel.coords)[:-1]
            partes.append('M' + ' L'.join(f'{x:.3f} {y:.3f}'.replace('.000', '') for x, y in pts) + ' Z')
    return ' '.join(partes)


def _logo():
    """O quadrado do logo e os traços do hexágono e do círculo (o logo do PIMHub simplificado para 16 px), sem o vão."""
    q = 7
    quadrado = box(1 + q, 1 + q, 31 - q, 31 - q).buffer(q, quad_segs=16)
    hexagono = LinearRing([(16, 5.5), (25.1, 10.75), (25.1, 21.25), (16, 26.5), (6.9, 21.25), (6.9, 10.75)])
    tracos = unary_union([hexagono.buffer(1.3, quad_segs=8, join_style='round'),
                          Point(16, 16).buffer(5.4, quad_segs=24).difference(Point(16, 16).buffer(3.0, quad_segs=24))])
    vao = Point(*CENTRO).buffer(VAO, quad_segs=32)
    return quadrado.difference(vao), tracos.intersection(quadrado).difference(vao)


def svg(estado, sabor):
    cor, cor_glifo, glifo = ESTADOS[estado]
    fundo, tracos = _logo()
    if sabor == 'colored':
        corpo = (f'<path fill="{AMARELO}" fill-rule="evenodd" d="{_caminho(fundo)}"/>'
                 f'<path fill="{AZUL}" fill-rule="evenodd" d="{_caminho(tracos)}"/>')
    else:                       # monocromático: o logo numa cor só, com os traços vazados; o glifo na cor oposta
        tinta = '#FFFFFF' if sabor == 'white' else '#000000'
        cor, cor_glifo = tinta, '#000000' if sabor == 'white' else '#FFFFFF'
        corpo = f'<path fill="{tinta}" fill-rule="evenodd" d="{_caminho(fundo.difference(tracos))}"/>'
    x, y = CENTRO
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 32 32">{corpo}'
            f'<circle cx="{x:g}" cy="{y:g}" r="{SELO:g}" fill="{cor}"/>'
            f'<g transform="translate({x:g} {y:g}) scale({ESCALA:.4f})">{glifo.format(c=cor_glifo)}</g></svg>\n')


def gravar():
    feitos = []
    for sabor in ('colored', 'white', 'black'):
        for estado in ESTADOS:
            destino = os.path.join(TEMA, sabor, f'{estado}.svg')
            if estado == 'state-info' and not os.path.exists(destino):
                continue                # o colored não tem o state-info (o Nextcloud também não)
            with open(destino, 'w', encoding='utf-8') as f:
                f.write(svg(estado, sabor))
            feitos.append(destino)
    return feitos


if __name__ == '__main__':
    for d in gravar():
        print(os.path.relpath(d, os.path.join(TEMA, '..')))
