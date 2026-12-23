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
    # ---------------- Word
    try:
        print('===== WORD'); pg, f = abre('1'); pg.screenshot(path='fotos/word_0.png'); abas(pg, f, 'word')
        tente('idioma do texto', lambda: f.evaluate("(()=>{const l=window.__api.asc_getAvailableLanguages&&window.__api.asc_getAvailableLanguages; const c=[...document.querySelectorAll('#btn-doc-lang, #status-label-lang, #label-lang')].map(e=>e.innerText).join('|'); return c+' '+(document.querySelector('#statusbar')||{}).innerText})()").replace('\n', ' '))
        tente('fontes', lambda: f.evaluate("(()=>{const s=DE.getCollection('Common.Collections.Fonts'); return s? s.length+' '+s.pluck('name').slice(0,200).join(', '):'?'})()")[:2500])
        pg.mouse.click(600, 330); pg.keyboard.press('Control+End'); time.sleep(.5)
        tente('digitar com erro de portugues', lambda: (pg.keyboard.type(' O reu nao aprezentou contestasao no praso legal.', delay=25), time.sleep(3), pg.screenshot(path='fotos/word_ortografia.png'), 'veja a foto')[-1])
        tente('negrito', lambda: (pg.keyboard.press('Shift+Home'), pg.keyboard.press('Control+B'), time.sleep(.4), 'ok')[-1])
        tente('procurar e trocar', lambda: (pg.keyboard.press('Control+H'), time.sleep(1.5), pg.screenshot(path='fotos/word_trocar.png'), 'veja a foto')[-1])
        pg.keyboard.press('Escape')
        tente('trocar tudo pela api', lambda: (f.evaluate("(()=>{const p=new AscCommon.CSearchSettings(); p.SetText('autor'); p.SetMatchCase(false); p.SetWholeWords(false); window.__api.asc_replaceText(p,'requerente',true); return 1})()"), time.sleep(1), 'ok')[-1])
        tente('comentario', lambda: f.evaluate("(()=>{const c=new Asc.asc_CCommentDataWord(null); c.asc_putText('Conferir'); c.asc_putUserName('Lab'); c.asc_putTime('1798058000000'); c.asc_putOnlyOfficeTime('1798058000000'); c.asc_putSolved(false); window.__api.asc_addComment(c); return 'ok'})()"))
        tente('tabela', lambda: (pg.keyboard.press('Control+End'), pg.keyboard.press('Enter'), f.evaluate('window.__api.put_Table(3,2)'), time.sleep(.6), 'ok')[-1])
        tente('quebra de pagina', lambda: (pg.keyboard.press('Control+End'), pg.keyboard.press('Control+Enter'), 'ok')[-1])
        tente('alteracoes controladas', lambda: (f.evaluate('window.__api.asc_SetLocalTrackRevisions ? window.__api.asc_SetLocalTrackRevisions(true) : window.__api.asc_SetTrackRevisions(true)'), pg.keyboard.type('Trecho revisado.', delay=15), time.sleep(.8), 'ok')[-1])
        pg.screenshot(path='fotos/word_fim.png'); tente('salvar', lambda: salvar(pg, f, '1'))
        def ver():
            x = zipfile.ZipFile(io.BytesIO(baixar('1'))); t = x.read('word/document.xml').decode()
            return {'negrito': '<w:b/>' in t or '<w:b w:val' in t, 'trocou': 'requerente' in t and 'O autor' not in t, 'comentario': 'word/comments.xml' in x.namelist() and 'Conferir' in x.read('word/comments.xml').decode(), 'tabelas': t.count('<w:tbl>'), 'quebra': 'w:type="page"' in t, 'revisao': '<w:ins ' in t, 'cabecalho': any('Exemplo' in x.read(n).decode() for n in x.namelist() if 'header' in n), 'paragrafos': t.count('<w:p ')+t.count('<w:p>'), 'lang': sorted(set(re.findall(r'w:lang w:val="([^"]+)', t + x.read('word/styles.xml').decode())))}
        tente('conferir o docx', ver); print('FORA', sorted(pg.fora)); pg.close()
    except Exception: traceback.print_exc()
    # ---------------- Excel
    try:
        print('===== EXCEL'); pg, f = abre('2'); pg.screenshot(path='fotos/excel_0.png'); abas(pg, f, 'excel')
        def cel(ref, txt):
            f.evaluate(f"window.__api.asc_findCell('{ref}')"); time.sleep(.3); pg.keyboard.type(txt, delay=25); pg.keyboard.press('Enter'); time.sleep(.5)
        def valor(ref): return f.evaluate(f"(()=>{{window.__api.asc_findCell('{ref}'); const i=window.__api.asc_getCellInfo(); return i.asc_getText()+' | '+(i.asc_getFormula?i.asc_getFormula():'')}})()")
        tente('idioma das formulas', lambda: f.evaluate("(()=>{const c=SSE.getController('Main'); return 'loc '+window.__api.asc_getLocale()+' '+(window.Common.localStorage.getItem('sse-settings-func-locale')||'-')+' '+(c.appOptions.lang)+' dec '+window.__api.asc_getDecimalSeparator()})()"))
        tente('=SOMA', lambda: (cel('F2', '=SOMA(B2:B13)'), valor('F2'))[-1])
        tente('=SUM', lambda: (cel('F3', '=SUM(B2:B13)'), valor('F3'))[-1])
        tente('=SE com ponto e virgula', lambda: (cel('F4', '=SE(B2>1000;"sim";"nao")'), valor('F4'))[-1])
        tente('=PROCV', lambda: (cel('F5', '=PROCV("03/2026";A2:D13;2;FALSO)'), valor('F5'))[-1])
        tente('numero com virgula', lambda: (cel('F6', '1234,56'), valor('F6'))[-1])
        tente('data', lambda: (cel('F7', '23/12/2026'), valor('F7'))[-1])
        tente('moeda', lambda: (cel('F8', 'R$ 1.500,75'), valor('F8'))[-1])
        tente('porcentagem', lambda: (cel('F9', '11%'), valor('F9'))[-1])
        pg.screenshot(path='fotos/excel_formulas.png')
        tente('filtro', lambda: (f.evaluate("(()=>{window.__api.asc_findCell('A1:D13'); window.__api.asc_addAutoFilter(null); return 1})()"), time.sleep(.8), 'ok')[-1])
        tente('ordenar', lambda: (f.evaluate("(()=>{window.__api.asc_findCell('B2'); window.__api.asc_sortColFilter(Asc.c_oAscSortOptions.Descending,'',undefined,undefined,true); return 1})()"), time.sleep(.8), valor('B2'))[-1])
        tente('congelar', lambda: (f.evaluate("(()=>{window.__api.asc_findCell('B2'); window.__api.asc_freezePane(); return 1})()"), time.sleep(.5), 'ok')[-1])
        tente('nova aba', lambda: (f.evaluate("window.__api.asc_addWorksheet('Resumo')"), time.sleep(.8), f.evaluate('window.__api.asc_getWorksheetsCount()'))[-1])
        pg.screenshot(path='fotos/excel_fim.png'); tente('salvar', lambda: salvar(pg, f, '2'))
        def verx():
            import openpyxl
            w = openpyxl.load_workbook(io.BytesIO(baixar('2'))); a = w.worksheets[0]
            return {'abas': w.sheetnames, **{c: (a[c].value, a[c].number_format) for c in ('F2', 'F4', 'F5', 'F6', 'F7', 'F8', 'F9')}, 'filtro': a.auto_filter.ref, 'congelado': a.freeze_panes}
        tente('conferir o xlsx', verx); print('FORA', sorted(pg.fora)); pg.close()
    except Exception: traceback.print_exc()
    # ---------------- PDF
    try:
        print('===== PDF'); pg, f = abre('3'); pg.screenshot(path='fotos/pdf_0.png'); abas(pg, f, 'pdf')
        tente('modo de edicao', lambda: f.evaluate("(()=>{const m=PDFE.getController('Main'); const o=m.appOptions||{}; return JSON.stringify({isEdit:o.isEdit,isPDFEdit:o.isPDFEdit,canPDFEdit:o.canPDFEdit,canEdit:o.canEdit,isAnnot:o.isPDFAnnotate,isFill:o.isPDFFill})})()"))
        def editar():
            for s in ("#id-toolbar-btn-edit-mode button", "[id*=edit-mode] button", "[id*=editmode] button", "button:has-text('Editar PDF')", "button:has-text('Edit PDF')", "button:has-text('Editar texto')"):
                x = f.locator(s).first
                if x.count() and x.is_visible(): x.click(); time.sleep(4); pg.screenshot(path='fotos/pdf_editar.png'); return s
            return 'sem o botao'
        tente('botao Editar PDF', editar)
        tente('clicar no texto', lambda: (pg.mouse.click(520, 260), time.sleep(1.2), pg.mouse.dblclick(520, 260), time.sleep(1), pg.keyboard.type('EDITADO ', delay=30), time.sleep(1), pg.screenshot(path='fotos/pdf_texto.png'), 'veja a foto')[-1])
        tente('abas no modo de edicao', lambda: f.evaluate(ABAS))
        abas(pg, f, 'pdfed')
        tente('salvar', lambda: salvar(pg, f, '3'))
        def verp():
            from pypdf import PdfReader
            r = PdfReader(io.BytesIO(baixar('3'))); return len(r.pages), 'EDITADO' in (r.pages[0].extract_text() or ''), (r.pages[0].extract_text() or '')[:160]
        tente('conferir o pdf', verp); print('FORA', sorted(pg.fora)); pg.close()
    except Exception: traceback.print_exc()

import base64, glob
from PIL import Image
for p in sorted(glob.glob('fotos/*.png')):
    im = Image.open(p).convert('RGB'); im.thumbnail((1150, 1150)); o = io.BytesIO(); im.save(o, 'JPEG', quality=52)
    t = base64.b64encode(o.getvalue()).decode(); print('FOTO', os.path.basename(p), len(t))
    for i in range(0, len(t), 4000): print('F|' + t[i:i + 4000])
