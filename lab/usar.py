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
        print('===== TARJA: quando o portugues chega e se os nomes trocados na espera valem')
        pg = b.new_context(viewport={'width': 1440, 'height': 860}).new_page(); pg.goto(B + '/host?f=3')
        pg.evaluate("""() => { const t0 = Date.now(); window.__t = []; (function ver(n) { let w = null, V = null;
          try { w = [...document.querySelectorAll('iframe')].map(x => x.contentWindow.document.querySelector('iframe')).filter(Boolean).map(x => x.contentWindow)[0]; V = w && w.PDFE && w.PDFE.Views; } catch (e) {}
          const v = V && V.RedactTab && V.RedactTab.prototype.capRedactPages;
          if (window.__t.length < 40 && (!window.__t.length || window.__t[window.__t.length - 1][1] !== String(v))) window.__t.push([Date.now() - t0, String(v)]);
          if (v !== 'Redigir páginas') { if (n < 400) setTimeout(() => ver(n + 1), 150); return; }
          Object.assign(V.Toolbar.prototype, {textTabRedact: 'Tarjar'}); Object.assign(V.RedactTab.prototype, {capMarkRedact: 'Marcar o que tarjar', capRedactPages: 'Tarjar páginas', capFindRedact: 'Encontrar e tarjar', capApplyRedactions: 'Aplicar as tarjas'});
          window.__t.push([Date.now() - t0, 'trocou']); })(0); }""")
        f = quadro(pg)
        for _ in range(80):
            if any('Document_Loaded' in m[1] for m in pg.evaluate('window.__msgs')): break
            time.sleep(.5)
        time.sleep(5); print('TEMPOS', pg.evaluate('window.__t'))
        tente('entrar no modo', lambda: (f.evaluate("window.Common.NotificationCenter.trigger('pdf:mode-apply','edit')"), time.sleep(3), f.evaluate(ABAS))[-1])
        f.locator('.tabs .ribtab', has_text=re.compile('Tarjar|Redigir')).first.click(); time.sleep(1.2); print('BOTOES', f.evaluate("[...document.querySelectorAll('.toolbar .panel.active button .caption, .toolbar .panel.active .caption')].filter(e=>e.offsetParent).map(e=>e.innerText.trim())"))
        pg.screenshot(path='fotos/tarja.png')
    except Exception:
        traceback.print_exc()
