import io, json, os, re, time, traceback, urllib.request, zipfile
from playwright.sync_api import sync_playwright
os.makedirs('fotos', exist_ok=True)
B = 'http://lab.local:8080'
def baixar(k): return urllib.request.urlopen(f'http://127.0.0.1:8090/ver/{k}').read()
def grav(k): return len([g for g in json.loads(urllib.request.urlopen('http://127.0.0.1:8090/gravacoes').read()) if g['k'] == k])
def quadro(pg):
    for _ in range(90):
        for f in pg.frames:
            if f.name == 'frameEditor' or 'web-apps/apps/' in f.url and '/main/' in f.url: return f
        time.sleep(1)
def tente(nome, f):
    try: print('  ', nome, '->', f(), flush=True)
    except Exception as e: print('  ', nome, 'ERRO', repr(e)[:260], flush=True)
ABAS = "[...document.querySelectorAll('.tabs .ribtab')].filter(e=>e.offsetParent).map(e=>e.innerText.trim()).filter(Boolean)"
BOTOES = """[...document.querySelectorAll('.toolbar .panel.active .btn-toolbar, .toolbar .panel.active button')].filter(e=>e.offsetParent).map(e=>(e.classList.contains('disabled')||e.closest('.disabled')?'(x)':'')+((e.innerText||'').trim()||(e.getAttribute('data-original-title')||e.getAttribute('ratip')||e.title||e.getAttribute('aria-label')||'?')).replace(/\\s+/g,' '))"""
with sync_playwright() as pw:
    b = pw.chromium.launch()
    def abre(k):
        pg = b.new_context(viewport={'width': 1440, 'height': 860}, accept_downloads=True).new_page(); pg.fora = set()
        pg.on('request', lambda r: pg.fora.add(r.url.split('/')[2]) if 'lab.local' not in r.url and r.url.startswith('http') else None)
        t = time.time(); pg.goto(B + '/host?f=' + k); f = quadro(pg)
        for _ in range(120):
            if any('Document_Loaded' in m[1] for m in pg.evaluate('window.__msgs')): break
            time.sleep(.5)
        print('abriu em %.1fs' % (time.time() - t)); time.sleep(6)
        f.evaluate("window.__api = (window.Asc && window.Asc.editor) || window.editor; 1")
        return pg, f
    def abas(pg, f, nome):
        nomes = f.evaluate(ABAS); print('ABAS', nomes)
        for n, a in enumerate(nomes):
            if n == 0: continue
            try:
                f.locator('.tabs .ribtab', has_text=a).first.click(); time.sleep(1.2); pg.screenshot(path=f'fotos/{nome}_aba{n}.png')
                print('  ABA', a, '|', ' ; '.join(f.evaluate(BOTOES))[:900])
            except Exception as e: print('  ABA', a, 'ERRO', repr(e)[:160])
        tente('menu arquivo', lambda: (f.locator('.tabs .ribtab').first.click(), time.sleep(1.5), pg.screenshot(path=f'fotos/{nome}_arquivo.png'), f.evaluate("[...document.querySelectorAll('.panel-menu .fm-btn')].filter(e=>e.offsetParent).map(e=>e.innerText.trim())"))[-1])
        tente('voltar do arquivo', lambda: (f.locator('.tabs .ribtab').nth(1).click(), time.sleep(1), 'ok')[-1])
        print('LATERAIS', f.evaluate("[...document.querySelectorAll('.tool-menu button, .tool-menu .btn')].filter(e=>e.offsetParent).map(e=>e.getAttribute('data-original-title')||e.title||e.id)"))
    def salvar(pg, f, k):
        n = grav(k); f.evaluate('window.__api.asc_Save(false)')
        for _ in range(40):
            time.sleep(.5)
            if grav(k) > n: return 'gravou'
        return 'NAO gravou'
    try:
        print('===== WORD'); pg, f = abre('1'); pg.screenshot(path='fotos/word_0.png')
        tente('menu', lambda: (f.locator('.tabs .ribtab').first.click(), time.sleep(1.5), f.evaluate("[...document.querySelectorAll('.panel-menu .fm-btn')].filter(e=>e.offsetParent).map(e=>e.innerText.trim())"))[-1]); pg.close()
        print('===== PDF'); pg, f = abre('3')
        MUDOU = "window.__api.isDocumentModified ? window.__api.isDocumentModified() : '-'"
        TARJA = """(()=>{const V=PDFE.Views, C=PDFE.Controllers, r=[];
          const por=(alvo,o)=>{ if(!alvo) return r.push('sem'); Object.assign(alvo.prototype||alvo,o); r.push('ok') };
          por(V.RedactTab,{capMarkRedact:'Marcar o que tarjar',capRedactPages:'Tarjar páginas',capFindRedact:'Encontrar e tarjar',capApplyRedactions:'Aplicar as tarjas'});
          por(V.Toolbar,{textTabRedact:'Tarjar'}); por(V.DocumentHolder,{textRedact:'Tarjar texto',tipRedact:'Tarjar texto'});
          return r.join() + ' ' + PDFE.getController('Toolbar').toolbar.textTabRedact })()"""
        tente('nomes da tarja', lambda: f.evaluate(TARJA))
        tente('entrar no modo', lambda: (f.evaluate("window.Common.NotificationCenter.trigger('pdf:mode-apply','edit')"), time.sleep(3), f.evaluate(ABAS), f.evaluate(MUDOU))[-2:])
        def ver():
            from pypdf import PdfReader
            r = PdfReader(io.BytesIO(baixar('3'))); return len(r.pages), [('EDITADO' in (p.extract_text() or '')) for p in r.pages], [p.get('/Rotate') for p in r.pages], (r.pages[0].extract_text() or '')[:130]
        def botao(t): 
            x = f.locator('.toolbar .panel.active button, .toolbar .panel.active .btn-toolbar').filter(has_text=re.compile(t, re.S)).first; x.click(timeout=6000); time.sleep(1.5)
        tente('selecionar', lambda: (botao('Selecionar'), 'ok')[-1])
        tente('editar texto', lambda: (botao('Editar.*texto'), pg.screenshot(path='fotos/pdf_t1.png'), f.evaluate(MUDOU))[-1])
        tente('clicar e escrever', lambda: (pg.mouse.click(560, 330), time.sleep(1), pg.mouse.click(560, 330), time.sleep(1), pg.keyboard.press('Home'), pg.keyboard.type('EDITADO ', delay=40), time.sleep(1.5), pg.screenshot(path='fotos/pdf_t2.png'), f.evaluate(MUDOU))[-1])
        tente('salvar', lambda: salvar(pg, f, '3')); tente('conferir', ver)
        tente('girar', lambda: (pg.keyboard.press('Escape'), botao('Girar'), pg.screenshot(path='fotos/pdf_t3.png'), f.evaluate(MUDOU))[-1])
        pg.keyboard.press('Escape'); f.locator('.tabs .ribtab', has_text=re.compile('Tarjar|Redigir')).first.click(); time.sleep(1.2); pg.screenshot(path='fotos/pdf_t4.png')
        tente('marcar', lambda: (botao('Marcar'), pg.mouse.move(420, 325), pg.mouse.down(), pg.mouse.move(760, 335, steps=8), pg.mouse.up(), time.sleep(1.5), pg.screenshot(path='fotos/pdf_t5.png'), f.evaluate(MUDOU))[-1])
        tente('aplicar', lambda: (botao('Aplicar'), time.sleep(2), pg.screenshot(path='fotos/pdf_t6.png'), f.evaluate("[...document.querySelectorAll('.asc-window')].filter(x=>x.offsetParent).map(x=>x.innerText)"))[-1])
        tente('confirmar', lambda: (f.locator('.asc-window button').filter(has_text=re.compile('Aplicar|OK|Sim')).first.click(timeout=5000), time.sleep(3), pg.screenshot(path='fotos/pdf_t7.png'), f.evaluate(MUDOU))[-1])
        tente('salvar 2', lambda: salvar(pg, f, '3'))
        def tarja():
            from pypdf import PdfReader
            t = PdfReader(io.BytesIO(baixar('3'))).pages[0].extract_text(); return t.count('O autor requereu'), len(t)
        tente('o texto tarjado saiu do arquivo?', tarja); tente('conferir 2', ver); pg.close()
    except Exception: traceback.print_exc()

import base64, glob
from PIL import Image
for p in sorted(glob.glob('fotos/*.png')):
    im = Image.open(p).convert('RGB'); im.thumbnail((1150, 1150)); o = io.BytesIO(); im.save(o, 'JPEG', quality=52)
    t = base64.b64encode(o.getvalue()).decode(); print('FOTO', os.path.basename(p), len(t))
    for i in range(0, len(t), 4000): print('F|' + t[i:i + 4000])
