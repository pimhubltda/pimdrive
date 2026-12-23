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
    # ---------------- Word em portugues
    try:
        print('===== WORD'); pg, f = abre('1')
        pg.mouse.click(600, 330); pg.keyboard.press('Control+End'); pg.keyboard.press('Control+Home'); time.sleep(.5); pg.keyboard.press('End')
        tente('ortografia', lambda: (pg.keyboard.type(' O reu nao aprezentou contestasao no praso legal.', delay=25), time.sleep(4), pg.screenshot(path='fotos/word_ortografia.png'), f.evaluate("(document.querySelector('#statusbar')||{}).innerText").replace(chr(10), ' '))[-1])
        tente('salvar', lambda: salvar(pg, f, '1')); pg.close()
    except Exception: traceback.print_exc()
    # ---------------- PDF no modo de edicao
    try:
        print('===== PDF'); pg, f = abre('3')
        MODO = "(()=>{const o=PDFE.getController('Main').appOptions; return JSON.stringify({isPDFEdit:o.isPDFEdit,isAnnot:o.isPDFAnnotate})})()"
        MUDOU = "window.__api.isDocumentModified ? window.__api.isDocumentModified() : '-'"
        t = time.time()
        tente('modo de edicao pelo aviso', lambda: (f.evaluate("window.Common.NotificationCenter.trigger('pdf:mode-apply','edit')"), time.sleep(4), f.evaluate(MODO))[-1])
        print('   mudou so de entrar no modo?', f.evaluate(MUDOU)); pg.screenshot(path='fotos/pdf_editar.png'); abas(pg, f, 'pdfed')
        f.locator('.tabs .ribtab').nth(1).click(); time.sleep(1)
        def texto():
            x = f.locator("button:has-text('Editar texto')").first
            if x.count(): x.click(); time.sleep(2)
            pg.mouse.click(560, 330); time.sleep(1); pg.mouse.click(560, 330); time.sleep(1); pg.keyboard.press('Home'); pg.keyboard.type('EDITADO ', delay=40); time.sleep(1.5); pg.screenshot(path='fotos/pdf_texto.png'); return f.evaluate(MUDOU)
        tente('editar o texto', texto)
        def ver():
            from pypdf import PdfReader
            r = PdfReader(io.BytesIO(baixar('3'))); return len(r.pages), [('EDITADO' in (p.extract_text() or '')) for p in r.pages], [p.get('/Rotate') for p in r.pages], (r.pages[0].extract_text() or '')[:130]
        tente('salvar', lambda: salvar(pg, f, '3')); tente('conferir', ver)
        tente('caixa de texto', lambda: (f.evaluate("window.__api.asc_AddFreeTextAnnot ? 1 : 0"), 'veja')[-1])
        def clique(aba, rotulo, foto):
            f.locator('.tabs .ribtab', has_text=aba).first.click(); time.sleep(1); f.locator(f"button:has-text('{rotulo}')").first.click(); time.sleep(2.5); pg.screenshot(path=f'fotos/{foto}.png'); return f.evaluate(MUDOU)
        tente('girar pagina', lambda: clique('Editar', 'Girar', 'pdf_girar'))
        tente('tarja', lambda: clique('Redigir', 'Marcar', 'pdf_tarja'))
        tente('salvar 2', lambda: salvar(pg, f, '3')); tente('conferir 2', ver); pg.close()
    except Exception: traceback.print_exc()

import base64, glob
from PIL import Image
for p in sorted(glob.glob('fotos/*.png')):
    im = Image.open(p).convert('RGB'); im.thumbnail((1150, 1150)); o = io.BytesIO(); im.save(o, 'JPEG', quality=52)
    t = base64.b64encode(o.getvalue()).decode(); print('FOTO', os.path.basename(p), len(t))
    for i in range(0, len(t), 4000): print('F|' + t[i:i + 4000])
