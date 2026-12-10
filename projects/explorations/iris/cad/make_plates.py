"""Rebuild IRIS workshop plates and two correctly scaled SVG templates.
Run with Python 3 and reportlab in any directory. Coordinates in millimetres."""
from pathlib import Path
from math import hypot, cos, sin, radians
import xml.etree.ElementTree as ET
from reportlab.pdfgen.canvas import Canvas
from reportlab.lib.pagesizes import letter
from reportlab.lib.units import mm
from reportlab.lib.colors import HexColor
from reportlab.pdfbase.pdfmetrics import stringWidth

root=Path(__file__).resolve().parent
c=Canvas(str(root/'IRIS_Workshop_Plates.pdf'),pagesize=letter,pageCompression=1)
c.setTitle('IRIS workshop plates'); c.setAuthor('Amélie Thai')
W,H=letter
ink='#282725'; muted='#5D5A55'; line='#A4A099'; amber='#925810'; fine='#D4D1CA'
def tx(x,y,s,size=10,font='Helvetica',color=ink):
    c.setFont(font,size); c.setFillColor(HexColor(color)); c.drawString(x*mm,H-y*mm,s)
def segment(x1,y1,x2,y2,color=ink,width=.55,dash=None):
    c.setStrokeColor(HexColor(color)); c.setLineWidth(width); c.setDash(dash or [])
    c.line(x1*mm,H-y1*mm,x2*mm,H-y2*mm); c.setDash([])
def rect(x,y,w,h,color=ink,weight=.65,fill=None):
    c.setStrokeColor(HexColor(color)); c.setLineWidth(weight)
    if fill: c.setFillColor(HexColor(fill))
    c.rect(x*mm,H-(y+h)*mm,w*mm,h*mm,stroke=1,fill=bool(fill))
def circle(x,y,r,color=ink,width=.55):
    c.setStrokeColor(HexColor(color)); c.setLineWidth(width); c.circle(x*mm,H-y*mm,r*mm,stroke=1,fill=0)
def cross(x,y,size=1.8):
    segment(x-size,y,x+size,y); segment(x,y-size,x,y+size)
def hdim(x1,x2,y,word):
    segment(x1,y,x2,y,line)
    for x in [x1,x2]: segment(x,y-2,x,y+2,line)
    tw=stringWidth(word,'Courier',8)
    tx((x1+x2)/2-tw/(2*mm),y-1.7,word,8,'Courier',muted)
def wrap(x,y,msg,width=180,size=10,leading=5.3,font='Helvetica',color=ink):
    words=msg.split(); row=[]
    for word in words:
        if row and stringWidth(' '.join(row+[word]),font,size)>width*mm:
            tx(x,y,' '.join(row),size,font,color); y+=leading; row=[]
        row.append(word)
    if row: tx(x,y,' '.join(row),size,font,color); y+=leading
    return y
def header(number,title,sub):
    tx(16,15,'IRIS   /   KINETIC TRIPTYCH',8,'Helvetica-Bold',amber)
    tx(155,15,'WORKSHOP   PLATE   '+number,8,'Courier',muted)
    tx(16,29,title,21,'Helvetica-Bold')
    wrap(16,37,sub,size=10)
def footer(num):
    segment(16,259,199,259,fine)
    tx(16,266,'VIS 147A   /   AMÉLIE THAI',7.5,'Helvetica-Bold',muted)
    tx(154,266,'DESIGN TARGET   /   '+num,7.5,'Courier',muted)
    c.showPage()
def smallhead(x,y,s): tx(x,y,s,9,'Helvetica-Bold',amber)
def group(x,y,label,value):
    tx(x,y,label,8,'Courier',muted); tx(x,y+7,value,12,'Helvetica-Bold')

header('01','Deck and enclosure','Finished envelope and servo datums. All dimensions are in millimetres. The views on this sheet are drawn at 1:2.')
x,y,scale=27,60,.5
rect(x,y,150,52.5,ink,1)
for i,xc in enumerate([55,150,245],1):
    xx=x+xc*scale; yy=y+(105-58)*scale
    circle(xx,yy,18.8,line,.5); cross(xx,yy)
    segment(xx-18,yy,xx+18,yy,ink,1.4)
    tx(xx-2.5,y+47,'0'+str(i),8,'Courier',muted)
hdim(x,x+150,y-6,'300')
hdim(x+27.5,x+75,y+58,'95')
hdim(x+75,x+122.5,y+58,'95')
segment(183,y,183,y+52.5,line)
for yy in (y,y+52.5):segment(181,yy,185,yy,line)
tx(185,y+28,'105',8,'Courier',muted)
tx(27,126,'FRONT / VIEWER EDGE',8,'Courier',amber)
smallhead(16,139,'DATUM TRANSFER')
a=wrap(16,145,'Measure from the front-left corner of the deck as seen from above. Place shafts at X = 55, 150 and 245. Each is 58 from the front edge. Circles indicate the nominal swept envelope; they are not cut lines.')
a=wrap(16,a+1,'Mount the servos upright beneath a removable lid. Trace each servo body, screw tabs, cable exit and horn clearance from the physical component before cutting.')
smallhead(16,177,'FRONT ELEVATION')
rect(27,185,150,27.5,ink,.9)
tx(31,201,'IRIS',15,'Helvetica-Bold',ink)
rect(87,190,30,14,line)
for cx in (94.5,109.5):circle(cx,197,4,ink,.8)
rect(133,191,27,13,line);rect(136,193,21,9,ink)
tx(26,220,'Fixed sonar centered at X 150; display center near X 238. Fit both openings to your boards.',8,'Helvetica',muted)
smallhead(16,233,'3 MM STOCK  /  BUTT-JOINT ENCLOSURE')
wrap(16,240,'Top and bottom: 2 × 300 × 105. Front and back: 2 × 300 × 49. Ends: 2 × 99 × 49. Recalculate the side and end dimensions if your sheet thickness differs. Finished height is 55.')
footer('01')

header('02','Pleated panel pattern','Full size on US Letter. Print at 100% / actual size. Cut one left wing and one right wing per panel; make three pairs.')
P=7; proj=32.4/P; depth=10.9; facet=hypot(proj,depth); bw=facet*P
def heights(wing):
    # Rear view uses same world x handedness as the concept model: x is visitor's right.
    xx=[(-36+j*proj) if wing=='L' else (3.6+j*proj) for j in range(P+1)]
    return ([124.7-17*(abs(v)/36)**2+4.5*v/36 for v in xx],
            [5.5+6.5*abs(v)/36 for v in xx])
def pattern_coords(wing,ox,oy):
    top,bot=heights(wing)
    return [(ox+j*facet,oy-top[j]) for j in range(P+1)],[(ox+j*facet,oy-bot[j]) for j in range(P+1)]
for wing,ox in [('L',17),('R',115)]:
    upper,lower=pattern_coords(wing,ox,177)
    loop=upper+lower[::-1];curves=list(zip(loop,loop[1:]+[loop[0]]))
    for v,w in curves:segment(*v,*w,ink,.9)
    for j in range(1,P):
        segment(*upper[j],*lower[j],muted,.50,[3,2] if j%2 else [1,2])
    tx(ox+5,185,'LEFT WING' if wing=='L' else 'RIGHT WING',10,'Helvetica-Bold')
    tx(ox+5,191,'Outer edge at left' if wing=='L' else 'Outer edge at right',8,'Helvetica',muted)
hdim(17,17+bw,199,f'{bw:.1f} flat')
smallhead(16,210,'FOLD  /  FIT  /  LIGHT')
wrap(16,217,'Each wing has seven facets. Alternate mountain and valley folds. Compress the wing to 32.4 wide and 10.9 peak-to-trough. The inner edges should sit 7.2 apart around a 5.5-wide diffuser. Finished face width is 72.')
wrap(16,235,'Use separate tape hinges or paper tabs on the back. The outline has no glue allowance. Place three individually spaced pixels behind the slit at roughly 20, 66 and 110 above the deck.')
segment(16,253,66,253,ink,.8);segment(16,250,16,255,ink);segment(66,250,66,255,ink)
tx(70,254,'CHECK 50 mm after printing',8,'Courier',muted)
footer('02')

header('03','Power and signal map','Two positive rails. Join their ground references at one distribution point. The drawing shows electrical connectivity.')
def block(x,y,w,h,head,sub):
    rect(x,y,w,h,ink,.75);tx(x+3,y+6,head,9,'Helvetica-Bold');tx(x+3,y+11,sub,7.5,'Helvetica',muted)
block(16,53,70,16,'USB 5 V adapter or power bank','Own USB cable to Uno USB-B')
block(128,53,70,16,'Regulated 5 V actuator supply','Current-limited, sized for three motors + strip')
block(16,85,70,16,'Arduino Uno R3','5 V logic board')
block(128,85,70,16,'Insulated distribution terminals','+5 V and GND branches')
segment(51,69,51,85,ink,1);segment(163,69,163,85,ink,1)
segment(86,96,128,96,amber,1.3);tx(88,93,'COMMON GND',8,'Courier',amber)
smallhead(16,114,'FROM UNO')
for yy,l,r in [(122,'D3 / D5 / D9','Left / center / right servo signal'),(130,'D6 via 330 ohms','First LED DIN; DOUT goes to the next pixel'),(138,'D7 / D8','HC-SR04 TRIG / ECHO'),(146,'A4 / A5','OLED SDA / SCL'),(154,'5 V + GND','HC-SR04 and verified 5 V-tolerant OLED')]:
    tx(16,yy,l,9,'Courier');tx(61,yy,r,10)
smallhead(16,170,'FROM ACTUATOR DISTRIBUTION')
wrap(16,177,'Split +5 V and GND to each servo and to each three-pixel group. Route high-current paths through rated terminals. Keep data direction left to center to right. Put the 330-ohm resistor near the first DIN.')
wrap(16,195,'Place a 1000 microfarad electrolytic capacitor rated at least 6.3 V near the first pixel power input. Its negative lead goes to GND. Leave the two positive rails isolated; the shared connection between rails is ground.')
smallhead(16,217,'DESIGN CURRENT')
wrap(16,224,'For chosen servos whose specified peak is at most 1.0 A each, allow (3 × 1.0 A + 9 × 0.060 A) × 1.25 = 4.43 A. A regulated 5 V, 5 A supply meets this example. Confirm the servo voltage, peak current, terminal ratings and supply label before wiring.')
footer('03')

header('04','Commissioning worksheet','Record physical observations here after assembly. The criteria below are acceptance targets for a bench session.')
smallhead(16,54,'BEFORE ASSEMBLY')
a=wrap(16,61,'Servo model / rated voltage and peak current ____________________________')
a=wrap(16,a+2,'Strip type / voltage / color order ______________________________________')
a=wrap(16,a+2,'OLED type / address / logic voltage ___________________________________')
a=wrap(16,a+2,'Actuator supply / logic power / date ___________________________________')
smallhead(16,101,'A. NEUTRAL AND CLEARANCE')
a=wrap(16,108,'Set CENTER_ONLY true and power the unloaded servos. Align the horns to front-facing neutral. Switch both supplies off, fit one panel, leave a slack cable loop, then set CENTER_ONLY false. Test one panel before fitting all three.')
smallhead(16,135,'B. POSITION AND DISPLAY')
labels=[('55 cm','IDLE','0 / 0 / 0'),('25 cm','FITTING','-35 / +20 / +35'),('7 cm','PRIVATE','+25 / -20 / -25'),('12 cm after 7','PRIVATE','Hold closed'),('20 cm','FITTING','Reopen'),('No echo','IDLE','8 missed readings')]
for x,s in [(16,'TARGET'),(62,'OLED'),(103,'YAW  L / C / R'),(162,'OBSERVED')]:tx(x,145,s,8,'Courier',muted)
for i,(a,b,d) in enumerate(labels):
    yp=153+i*7.8
    tx(16,yp,a,9);tx(62,yp,b,9,'Helvetica-Bold');tx(103,yp,d,9);segment(162,yp+1,198,yp+1,line,.45)
smallhead(16,210,'C. LOADED REPEATABILITY')
wrap(16,217,'Compare angles to a printed protractor viewed from above. Aim within ±5 degrees after calibration. Repeat ten near/far cycles. Record any contact, buzzing, reset or cable snag and inspect the minimum supply voltage during motion.')
wrap(16,238,'Minimum measured rail voltage __________ V    Successful cycles ______ / 10')
wrap(16,246,'Observed fault or revision ______________________________________________')
footer('04')
c.save()

def svg_file(name,w,h):
    node=ET.Element('svg',xmlns='http://www.w3.org/2000/svg',width=f'{w}mm',height=f'{h}mm',viewBox=f'0 0 {w} {h}')
    return node
def write(node,name): ET.ElementTree(node).write(root/name,encoding='utf-8',xml_declaration=True)
def pts(values):return ' '.join(f'{x:.3f},{y:.3f}' for x,y in values)
s=svg_file('panel',190,135)
for kind,ox in [('L',4),('R',101)]:
    upper,lower=pattern_coords(kind,ox,131)
    ET.SubElement(s,'polygon',points=pts(upper+lower[::-1]),fill='none',stroke='#000000',**{'stroke-width':'.15'})
    for j in range(1,P):
        ET.SubElement(s,'polyline',points=pts([upper[j],lower[j]]),fill='none',stroke='#35799a' if j%2 else '#bf700d',**{'stroke-width':'.12'})
write(s,'Fin_wings_full_size.svg')
s=svg_file('deck',300,105)
ET.SubElement(s,'rect',x='0',y='0',width='300',height='105',fill='none',stroke='#000000',**{'stroke-width':'.15'})
for x in (55,150,245):
    for linepts in [[(x-2,47),(x+2,47)],[(x,45),(x,49)]]:
        ET.SubElement(s,'polyline',points=pts(linepts),fill='none',stroke='#35799a',**{'stroke-width':'.12'})
write(s,'Deck_datums_full_size.svg')
