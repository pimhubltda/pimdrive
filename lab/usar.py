import json, os, time, urllib.request
from playwright.sync_api import sync_playwright
os.makedirs('fotos', exist_ok=True)
B = 'http://lab.local:8080'
def grav(): return json.loads(urllib.request.urlopen('http://127.0.0.1:8090/gravacoes').read())
OUVIR = '''() => { const l = window.__l = []; const t0 = window.__t0 = Date.now();
  const api = (window.Asc && window.Asc.editor) || window.editor; window.__api = api;
  const r = {asc: !!(window.Asc && window.Asc.editor), editor: !!window.editor, reg: !!(api && api.asc_registerCallback), save: !!(api && api.asc_Save),
             acoes: window.Asc && window.Asc.c_oAscAsyncAction ? {Save: Asc.c_oAscAsyncAction.Save, Force: Asc.c_oAscAsyncAction.ForceSaveButton, ForceT: Asc.c_oAscAsyncAction.ForceSaveTimeout} : null,
             ctrl: ['DE','SSE','PE','PDFE'].filter(k => window[k])};
  if (api && api.asc_registerCallback) {
    ['asc_onStartAction','asc_onEndAction','asc_onDocumentModifiedChanged','asc_onDocumentCanSaveChanged','asc_onError'].forEach(n => api.asc_registerCallback(n, function(a,b){ l.push([Date.now()-t0, n, a, b]); }));
  }
  return r; }'''
EXT = '''() => { const w = document.getElementById('ed').contentWindow; window.__in = []; w.addEventListener('message', e => { let d = e.data; try { d = JSON.parse(d); } catch (x) {} if (d && d.event) window.__in.push([Date.now(), d.event, d.data && typeof d.data !== 'object' ? d.data : '']); }); return Object.keys(w.docEditor || {}); }'''
def quadro(pg):
    for _ in range(90):
        for f in pg.frames:
            if f.name == 'frameEditor' or 'web-apps/apps/' in f.url and '/main/' in f.url: return f
        time.sleep(1)
with sync_playwright() as pw:
    b = pw.chromium.launch()
    for k, nome in (('1', 'docx'), ('2', 'xlsx'), ('3', 'pdf')):
        try:
            print('=====', nome, flush=True)
            pg = b.new_context(viewport={'width': 1366, 'height': 850}).new_page()
            pg.on('dialog', lambda d: (print('DIALOGO', d.type, d.message[:80]), d.accept()))
            pg.goto(B + '/host?f=' + k)
            f = quadro(pg); print('quadro', f and f.url[:160])
            for _ in range(90):
                if any('Document_Loaded' in m[1] for m in pg.evaluate('window.__msgs')): break
                time.sleep(1)
            time.sleep(8)
            print('docEditor', pg.evaluate(EXT)); print('dentro', f.evaluate(OUVIR))
            pg.screenshot(path=f'fotos/{nome}_1.png')
            AVISO = "(() => [...document.querySelectorAll('.asc-window')].filter(x => x.offsetParent).map(x => x.innerText.slice(0, 90)))()"
            def digitar(t):
                if nome == 'pdf': return
                pg.mouse.click(600, 420); time.sleep(.3); pg.keyboard.type(t, delay=20)
            def fechar():
                x = f.query_selector('[id*=btn-close]') or f.query_selector('#btn-header-close, #header-btn-close, .btn-close-editor, #id-btn-close-editor')
                pg.evaluate('window.__msgs.length = 0'); x.click(); time.sleep(1.5)
                return f.evaluate(AVISO), [m[1][:60] for m in pg.evaluate('window.__msgs')], f.evaluate('window.__api.isDocumentModified ? window.__api.isDocumentModified() : "-"')
            digitar('abc'); print('SEM O AJUSTE: X logo depois de digitar', fechar())
            pg.screenshot(path=f'fotos/{nome}_2.png')
            for n in f.query_selector_all('.asc-window button'):
                if n.is_visible() and (n.inner_text() or '').strip().lower() in ('cancel', 'cancelar'): n.click(); break
            time.sleep(3)
            print('ajuste', f.evaluate("""() => { const app = window.DE || window.SSE || window.PDFE || window.PE; if (!app || !app.getController) return 'sem app'; const c = app.getController('Main');
               if (!c || typeof c.onRequestClose !== 'function') return 'sem controller'; c.onRequestClose = function () { window.Common.Gateway.requestClose(); }; return 'ok'; }"""))
            digitar('def'); print('COM O AJUSTE: X logo depois de digitar', fechar())
            digitar('ghi'); r = fechar(); print('de novo', r)
            print('salvar', f.evaluate('(() => { try { return String(window.__api.asc_Save(false)); } catch (e) { return "erro " + e.message; } })()')); time.sleep(4)
            print('gravou', [[g['auto'], g['fim'], g['mudou']] for g in grav() if g['k'] == k], 'mod', f.evaluate('window.__api.isDocumentModified ? window.__api.isDocumentModified() : "-"'))
            pg.screenshot(path=f'fotos/{nome}_3.png')
            pg.close(); time.sleep(12); print('depois de fechar', [[g['auto'], g['fim'], g['mudou']] for g in grav() if g['k'] == k], flush=True)
        except Exception as e:
            print('ERRO', nome, repr(e)[:600], flush=True)
            try: pg.screenshot(path=f'fotos/{nome}_erro.png')
            except Exception: pass
