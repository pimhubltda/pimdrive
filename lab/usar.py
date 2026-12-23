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
        AUTO = """() => { const t0 = Date.now(); window.__e = []; (function ver(n) { try {
          const w = [...document.querySelectorAll('iframe')].map(x => x.contentWindow.document.querySelector('iframe')).filter(Boolean).map(x => x.contentWindow)[0], P = w && w.PDFE;
          const V = P && P.Views; if (V && V.RedactTab && V.RedactTab.prototype.capRedactPages === 'Redigir páginas') { V.Toolbar.prototype.textTabRedact = 'Tarjar'; V.RedactTab.prototype.capRedactPages = 'Tarjar páginas'; }
          const M = P && P.getController && P.getController('Main'), T = P && P.getController && P.getController('Toolbar');
          if (M && T && M._isDocReady && T._isDocReady && M.api) { window.__e.push(['pronto', Date.now() - t0]);
            setTimeout(() => { try { if (!M.appOptions.canSwitchMode || M.appOptions.isPDFEdit) { window.__e.push('nao troca'); return; }
              if (!M.api.asc_CheckEditPassword(null)) { window.__e.push('protegido'); return; }
              w.Common.NotificationCenter.trigger('pdf:mode-apply', 'edit'); window.__e.push(['trocou', Date.now() - t0, M.appOptions.isPDFEdit]); } catch (e) { window.__e.push('erro ' + e); } }, 300); return; }
        } catch (e) { if (window.__e.length < 5) window.__e.push('x ' + e); } if (n < 400) setTimeout(() => ver(n + 1), 150); })(0); }"""
        for k in ('3', '4'):
            print('===== ARQUIVO', k)
            pg = b.new_context(viewport={'width': 1440, 'height': 860}).new_page(); er = []; pg.on('pageerror', lambda e: er.append(str(e)[:200])); pg.goto(B + '/host?f=' + k); pg.evaluate(AUTO); f = quadro(pg)
            for _ in range(80):
                if any('Document_Loaded' in m[1] for m in pg.evaluate('window.__msgs')): break
                time.sleep(.5)
            time.sleep(6); print('MODO', pg.evaluate('window.__e'), 'erros', er)
            f.evaluate("window.__api = (window.Asc && window.Asc.editor) || window.editor; 1")
            tente('abas', lambda: (f.evaluate(ABAS), f.evaluate("window.__api.isDocumentModified()"), f.evaluate("[...document.querySelectorAll('.asc-window')].filter(x=>x.offsetParent).map(x=>x.innerText)")))
            tente('botoes', lambda: f.evaluate("[...document.querySelectorAll('.toolbar .panel.active .caption')].filter(e=>e.offsetParent).map(e=>e.innerText.trim())"))
            print('MUDOU avisado', [m[1][:120] for m in pg.evaluate('window.__msgs') if 'StateChange' in m[1] or 'Modified' in m[1]][:4])
            if k == '3':
                tente('editar', lambda: (f.locator('.toolbar .panel.active button, .toolbar .panel.active .btn-toolbar').filter(has_text=re.compile('Editar.*texto', re.S)).first.click(timeout=6000), time.sleep(1.5), pg.mouse.click(560, 330), time.sleep(1), pg.mouse.click(560, 330), time.sleep(1), pg.keyboard.press('Home'), pg.keyboard.type('EDITADO ', delay=40), time.sleep(1.5), f.evaluate("window.__api.isDocumentModified()"))[-1])
                tente('salvar', lambda: salvar(pg, f, '3'))
                def ver():
                    from pypdf import PdfReader
                    return 'EDITADO' in PdfReader(io.BytesIO(baixar('3'))).pages[0].extract_text()
                tente('conferir', ver)
    except Exception:
        traceback.print_exc()
