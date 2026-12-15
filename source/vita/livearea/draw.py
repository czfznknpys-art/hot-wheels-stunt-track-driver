"""Optional source for the original LiveArea art. Regenerate with Inkscape and ImageMagick."""
import math
from pathlib import Path
import subprocess
import tempfile

OUT = Path(__file__).resolve().parent
DEFS = """
<defs>
<linearGradient id="sky" x2="0%" y2="100%">
<stop stop-color="#05102c"/><stop offset=".58" stop-color="#1949aa"/>
<stop offset="1" stop-color="#070c23"/></linearGradient>
<linearGradient id="gold" x2="0%" y2="100%">
<stop stop-color="#fff998"/><stop offset=".45" stop-color="#ffd50c"/>
<stop offset=".55" stop-color="#ffb000"/><stop offset="1" stop-color="#ff7417"/></linearGradient>
<linearGradient id="silver" x2="0%" y2="100%">
<stop stop-color="#ffffff"/><stop offset=".47" stop-color="#d9f3ff"/>
<stop offset=".5" stop-color="#98c8fc"/><stop offset="1" stop-color="#ffffff"/></linearGradient>
<linearGradient id="car" x2="0%" y2="100%">
<stop stop-color="#ffec48"/><stop offset=".55" stop-color="#ff8121"/>
<stop offset=".57" stop-color="#ed3117"/><stop offset="1" stop-color="#a80c18"/></linearGradient>
</defs>
"""
# Angular, forward-leaning capitals for the title. No embedded font or game art.
GLYPHS = {
    'S':'M10 0H50V12H16V18H42L50 26V42L42 50H0V38H34V32H8L0 24V10Z',
    'T':'M0 0H50V14H33V50H17V14H0Z',
    'U':'M0 0H16V36H34V0H50V40L40 50H10L0 40Z',
    'N':'M0 0H17L35 27V0H50V50H34L15 23V50H0Z',
    'R':'M0 0H41L50 9V26L41 34L51 50H33L24 35H16V50H0ZM16 13V23H34V13Z',
    'A':'M0 50V10L11 0H40L50 10V50H34V36H16V50ZM16 13V24H34V13Z',
    'C':'M11 0H50V14H16V36H50V50H11L0 40V10Z',
    'K':'M0 0H16V18H21L33 0H51L34 24L51 50H32L21 32H16V50H0Z',
    'D':'M0 0H39L50 11V39L39 50H0ZM16 13V37H34V13Z',
    'I':'M0 0H30V12H23V38H30V50H0V38H7V12H0Z',
    'V':'M0 0H16L25 32L34 0H50L34 50H16Z',
    'E':'M0 0H50V12H16V19H46V31H16V38H50V50H0Z',
}


def title():
    result = '<g transform="translate(420 42) skewX(-14) scale(1.31 1.14)">'
    for shift, stroke, edge in [(7,9,'#050921'),(4,6,'#080d26'),(0,0,'none')]:
        x = -281
        for word, fill in [('STUNT','gold'),('TRACK','silver')]:
            for ch in word:
                result += (f'<path transform="translate({x} {shift})" fill="url(#{fill})" '
                           f'fill-rule="evenodd" stroke="{edge}" stroke-width="{stroke}" '
                           f'stroke-linejoin="round" d="{GLYPHS[ch]}"/>')
                x += 54
            x += 17
    result += '</g><g transform="translate(414 114) skewX(-14)">'
    result += '<path fill="#a70e24" d="M-148 4H148V41H-148Z"/>'
    result += '<path fill="#f22a26" d="M-148 0H148V37H-148Z"/>'
    x=-123
    for ch in 'DRIVER':
        result += (f'<path transform="translate({x} 5) scale(.61 .53)" fill="#fff" '
                   f'fill-rule="evenodd" d="{GLYPHS[ch]}"/>')
        x += 44 if ch!='I' else 32
    for sign in (1,-1):
        result += f'<g transform="scale({sign},1)">'
        for i, color in enumerate(('#ffcc0c','#ff8e0a','#f22a26')):
            result += f'<path fill="{color}" transform="translate({157+i*24} 0)" d="M0 0H18V37H0Z"/>'
        result += '</g>'
    return result+'</g>'


def background():
    result='<path fill="url(#sky)" d="M0 0H840V500H0Z"/>'
    for i in range(-12,13):
        result += f'<path fill="#2866d6" opacity=".28" d="M420 291 L{420+i*135} 500 h48 Z"/>'
    for i in range(12):
        y = 192+11*i
        result += (f'<path stroke="#76cbff" opacity=".45" stroke-width="2" '
                   f'd="M0 {y}h{180-i*11} M840 {y}h{-180+i*11}"/>')
    def point(i,j):
        x=i*44-j*18
        y=350+j*29+39*math.sin(x/193-.8)+.048*(840-x)
        return f'{x},{y:.2f}'
    for i in range(-1,26):
        for j in range(-2,10):
            dots=" ".join([point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)])
            color=('#08132b','#eff8ff')[(i+j)%2] if j>=0 else ('#ffbc15','#ef3619')[j+2]
            result+=f'<polygon fill="{color}" stroke="{color}" points="{dots}"/>'
    return result+title()


def racer():
    body = """
    <path fill="#071029" stroke="#fff6d0" stroke-width="5" stroke-linejoin="round"
      d="M20 88L29 61H49L43 46H15V37H72V42H103L121 33H166L205 60L250 69L265 89L254 103H16Z"/>
    <path fill="url(#car)" d="M20 87L29 61H61L53 44H18V39H71V43H104L120 35H165L202 61L248 71L261 86L258 93H22Z"/>
    <path fill="#071029" d="M87 60L123 39H162L192 60ZM22 88H39L51 94H22ZM230 91H258L253 98H218Z"/>
    <path fill="#52c7ff" d="M128 41H147L104 57H99ZM162 41L185 57H177Z"/>
    <path fill="#fffce2" d="M67 65H217L120 75L104 83H53L100 74Z M228 72L249 75L256 83H240Z"/>
    <path fill="#06102a" d="M92 91L125 78H183L159 91Z"/>
    """
    for x in (68,207):
        body+=f'<g transform="translate({x} 92)">'
        for r, color in [(28,'#071029'),(19,'#d2e7fd'),(15,'#374e87'),(7,'#fbc323')]:
            body+=f'<circle r="{r}" fill="{color}"/>'
        body+='</g>'
    return body


def badge(icon):
    result='<path fill="url(#sky)" d="M0 0h280v158H0Z"/>'
    for i in range(-1,19):
        for j in range(2):
            color=('#010919','#fffffa')[(i+j)%2]
            result+=f'<rect x="{i*16}" y="{j*16}" width="16" height="16" fill="{color}"/>'
    result+='<path fill="#ffbc08" d="M0 32H280V36H0Z"/>'
    result+='<path fill="#f23023" d="M0 36H280V40H0Z"/>'
    result+='<g transform="translate(0 12) rotate(-6 140 78)">'+racer()+'</g>'
    if icon:
        result=('<path fill="url(#sky)" d="M0 0H128V128H0Z"/>'
                '<g transform="translate(-8 9) scale(.51 .72)">'+result+'</g>')
    return result


def export(name,w,h,art):
    with tempfile.TemporaryDirectory() as temp:
        svg=Path(temp)/'design.svg'
        png=Path(temp)/'design.png'
        svg.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}">'+DEFS+art+'</svg>')
        subprocess.run(['inkscape',str(svg),'--export-filename='+str(png),'--export-width='+str(w*3)],check=True)
        subprocess.run(['magick',str(png),'-resize',f'{w}x{h}','-alpha','off','+dither',
                        '-colors','256','-strip','PNG8:'+str(OUT/name)],check=True)


if __name__=='__main__':
    export('bg.png',840,500,background())
    export('startup.png',280,158,badge(False))
    export('icon0.png',128,128,badge(True))
