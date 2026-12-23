# Um hospedeiro WOPI mínimo para o laboratório (documentos inventados).
import hashlib, html, io, json, re, time, urllib.parse, urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from docx import Document
from openpyxl import Workbook
from reportlab.pdfgen import canvas

SITE = 'http://lab.local:8080'
docs, travas = {}, {}
FRASE = 'O autor requereu administrativamente o benefício, conforme o processo juntado aos autos, e o pedido foi negado. '
b = io.BytesIO(); d = Document(); d.sections[0].header.paragraphs[0].text = 'Escritório Exemplo'; d.add_heading('Petição de teste', 1)
for n in range(14): d.add_paragraph(FRASE * 3)
t = d.add_table(rows=3, cols=3); t.style = 'Table Grid'
for r in t.rows:
    for n, c in enumerate(r.cells): c.text = f'Célula {n}'
from docx.oxml.ns import qn
d.styles.element.find(qn('w:docDefaults')).find('.//' + qn('w:lang')).set(qn('w:val'), 'pt-BR')
d.save(b); docs['1'] = ['Petição.docx', b.getvalue()]
b = io.BytesIO(); w = Workbook(); a = w.active; a.title = 'Cálculo'; a.append(['Mês', 'Salário', 'FGTS', 'Total'])
for n in range(2, 14): a.append([f'{n - 1:02d}/2026', 3000.5 + n, 240.04, f'=B{n}+C{n}'])
w.save(b); docs['2'] = ['Cálculo.xlsx', b.getvalue()]
b = io.BytesIO(); c = canvas.Canvas(b)
for n in range(3):
    c.setFont('Helvetica-Bold', 16); c.drawString(72, 760, f'Documento {n + 1}'); c.setFont('Helvetica', 11)
    for y in range(20): c.drawString(72, 720 - y * 18, FRASE[:88])
    c.showPage()
c.save(); docs['3'] = ['Documento.pdf', b.getvalue()]
from reportlab.lib.pdfencrypt import StandardEncryption
b = io.BytesIO(); c = canvas.Canvas(b, encrypt=StandardEncryption('', ownerPassword='dono', canModify=0, canAnnotate=1))
c.drawString(72, 700, FRASE[:88]); c.showPage(); c.save(); docs['4'] = ['Protegido.pdf', b.getvalue()]
versao = {k: 1 for k in docs}
gravacoes = []


def acao(ext):
    xml = urllib.request.urlopen('http://127.0.0.1:9981/hosting/discovery', timeout=20).read().decode()
    m = [x for x in re.findall(r'<action [^>]*>', xml) if f'ext="{ext}"' in x and 'name="edit"' in x]
    u = html.unescape(re.search(r'urlsrc="([^"]+)"', m[0]).group(1))
    u = re.sub(r'<[^>]*>', '', u)
    p = urllib.parse.urlsplit(u)
    return f'{SITE}/euro-office{p.path}?{p.query}'


class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass

    def manda(self, corpo, tipo='application/json', status=200, extra=()):
        corpo = corpo if isinstance(corpo, bytes) else corpo.encode()
        self.send_response(status); self.send_header('Content-Type', tipo); self.send_header('Content-Length', str(len(corpo)))
        for k, v in extra: self.send_header(k, v)
        self.end_headers(); self.wfile.write(corpo)

    def do_GET(self):
        p = urllib.parse.urlsplit(self.path)
        if p.path == '/host':
            k = urllib.parse.parse_qs(p.query)['f'][0]
            a = acao(docs[k][0].rsplit('.', 1)[1])
            a += ('' if a.endswith(('?', '&')) else '&') + 'wopisrc=' + urllib.parse.quote(f'{SITE}/wopi/files/{k}', safe='') + '&ui=pt-BR&rs=pt-BR'
            cfg = '{"editorConfig":{"customization":{"forcesave":true,"feedback":false,"suggestFeature":false,"features":{"featuresTips":false}}}}'
            self.manda(f'''<!doctype html><body style="margin:0"><iframe name="ed" id="ed" style="border:0;width:100vw;height:100vh"></iframe>
<form id="f" method="post" action="{html.escape(a)}" target="ed"><input name="access_token" value="chave"><input name="access_token_ttl" value="{int(time.time() * 1000) + 36000000}"><input name="docs_api_config" value="{html.escape(cfg)}"></form>
<script>window.__msgs=[];addEventListener('message',e=>{{window.__msgs.push([Date.now(),String(e.data).slice(0,300)])}});document.getElementById('f').submit()</script>''', 'text/html; charset=utf-8')
        elif p.path == '/gravacoes':
            self.manda(json.dumps(gravacoes))
        elif p.path.startswith('/ver/'):
            self.manda(docs[p.path.split('/')[2]][1], 'application/octet-stream')
        elif p.path.endswith('/contents'):
            self.manda(docs[p.path.split('/')[3]][1], 'application/octet-stream')
        elif p.path.startswith('/wopi/files/'):
            k = p.path.split('/')[3]; n, c = docs[k]
            self.manda(json.dumps({'BaseFileName': n, 'Size': len(c), 'OwnerId': '1', 'UserId': '1', 'UserFriendlyName': 'Laboratório', 'UserCanWrite': True,
                                   'UserCanNotWriteRelative': True, 'PostMessageOrigin': SITE, 'Version': f'v{versao[k]}', 'SupportsUpdate': True, 'SupportsLocks': True,
                                   'SupportsGetLock': True, 'ClosePostMessage': True, 'ReadOnly': False, 'SupportsRename': False, 'BreadcrumbDocName': n}))
        else:
            self.manda('nada', 'text/plain', 404)

    def do_POST(self):
        p = urllib.parse.urlsplit(self.path); k = p.path.split('/')[3]
        corpo = self.rfile.read(int(self.headers.get('Content-Length') or 0)); op = self.headers.get('X-WOPI-Override', '')
        if p.path.endswith('/contents'):
            docs[k][1] = corpo; versao[k] += 1
            g = {'t': int(time.time() * 1000), 'k': k, 'tam': len(corpo), 'auto': self.headers.get('X-LOOL-WOPI-IsAutosave'), 'fim': self.headers.get('X-LOOL-WOPI-IsExitSave'), 'mudou': self.headers.get('X-LOOL-WOPI-IsModifiedByUser')}
            gravacoes.append(g); print('GRAVOU', g, flush=True)
            self.manda('{}'); return
        atual = travas.get(k, ''); lock = self.headers.get('X-WOPI-Lock', '')
        if op == 'GET_LOCK': self.manda('', status=200, extra=[('X-WOPI-Lock', atual)]); return
        if op == 'UNLOCK': travas.pop(k, None)
        else: travas[k] = lock
        print(op, k, flush=True)
        self.manda('')


ThreadingHTTPServer(('127.0.0.1', 8090), H).serve_forever()
