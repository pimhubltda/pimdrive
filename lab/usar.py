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
            def passo(txt, espera=5):
                time.sleep(espera)
                t0 = f.evaluate('window.__t0'); l = f.evaluate('(() => { const x = window.__l.map(a => a.map(v => typeof v === "object" ? String(v) : v)); window.__l.length = 0; return x; })()')
                e = pg.evaluate('(() => { const x = window.__in.slice(); window.__in.length = 0; return x; })()'); m = pg.evaluate('(() => { const x = window.__msgs.slice(); window.__msgs.length = 0; return x; })()')
                print('--', txt); print('   motor', l); print('   gateway', [[a[0] - t0] + a[1:] for a in e if a[1] != 'onUserActivity']); print('   pagina', [[a[0] - t0, a[1][:120]] for a in m]); print('   gravou', [[g['t'] - t0, g['auto'], g['fim'], g['mudou']] for g in grav() if g['k'] == k])
                print('   estado', f.evaluate('(() => { const a = window.__api; const q = n => { try { return a[n] ? a[n]() : "-"; } catch (e) { return "erro " + e.message; } }; return {mod: q("isDocumentModified"), amod: q("asc_isDocumentModified"), pode: q("asc_isDocumentCanSave")}; })()'), flush=True)
            def digitar(t):
                if nome == 'pdf': return
                pg.mouse.click(600, 420); time.sleep(.3); pg.keyboard.type(t, delay=60)
                if nome == 'xlsx': pg.keyboard.press('Enter')
            passo('aberto', 1)
            digitar('primeira mudanca'); passo('digitou', 8)
            pg.keyboard.press('Control+s'); passo('Ctrl+S', 8)
            digitar('segunda'); passo('digitou de novo', 6)
            print('asc_Save', f.evaluate('(() => { try { return window.__api.asc_Save(false); } catch (e) { return "erro " + e.message; } })()')); passo('asc_Save(false)', 8)
            digitar('terceira'); pg.keyboard.press('Control+s'); passo('digitou e Ctrl+S em seguida', 8)
            pg.keyboard.press('Control+s'); passo('Ctrl+S sem mudanca', 6)
            digitar('quarta'); time.sleep(6)
            btn = f.evaluate('''() => [...document.querySelectorAll('[id*=close],[class*=close],[id*=save],[class*=save]')].filter(x => x.offsetParent).slice(0, 30).map(x => [x.id, String(x.className).slice(0, 80), Math.round(x.getBoundingClientRect().x), Math.round(x.getBoundingClientRect().y)])''')
            print('botoes', btn)
            x = f.query_selector('#btn-header-close, #header-btn-close, .btn-close-editor, #id-btn-close-editor') or f.query_selector('[id*=btn-close]')
            print('X', x and x.get_attribute('id'))
            if x: x.click()
            passo('clicou no X com mudanca nao salva', 4); pg.screenshot(path=f'fotos/{nome}_2.png')
            pg.close(); time.sleep(12); print('depois de fechar', [[g['auto'], g['fim'], g['mudou']] for g in grav() if g['k'] == k], flush=True)
        except Exception as e:
            print('ERRO', nome, repr(e)[:600], flush=True)
            try: pg.screenshot(path=f'fotos/{nome}_erro.png')
            except Exception: pass
