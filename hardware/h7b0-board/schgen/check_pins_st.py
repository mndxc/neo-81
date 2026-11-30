"""Check U1's pin assignments against ST's own pin database (the data CubeMX uses).

Independent of DS12110's tables: ST publishes CubeMX's MCU and GPIO-AF files at
https://github.com/STMicroelectronics/STM32_open_pin_data. First run 2026-11-30
(ST commit 45c0459): 100/100 pins OK. Usage:

  git clone --depth 1 --filter=blob:none --sparse https://github.com/STMicroelectronics/STM32_open_pin_data.git
  (cd STM32_open_pin_data && git sparse-checkout set --no-cone '/mcu/STM32H743V*' '/mcu/IP/GPIO-STM32H747*')
  kicad-cli sch export netlist --format kicadxml -o main.net.xml h7b0-board.kicad_sch
  python3 check_pins_st.py --u1 main.net.xml > u1_pins.tsv
  python3 -I check_pins_st.py STM32_open_pin_data/mcu/STM32H743VGTx.xml \
      STM32_open_pin_data/mcu/IP/GPIO-STM32H747_gpio_v1_0_Modes.xml u1_pins.tsv
"""
import sys, xml.etree.ElementTree as ET
if sys.argv[1]=='--u1':  # write the U1 pin table from a KiCad XML netlist
    r=ET.parse(sys.argv[2]).getroot()
    rows=sorted((int(x.get('pin')),x.get('pinfunction') or '',n.get('name')) for n in r.iter('net') for x in n.iter('node') if x.get('ref')=='U1')
    for row in rows: print(*row, sep='\t')
    sys.exit()
mcu_xml, gpio_xml, pins_tsv = sys.argv[1:4]
ns={'m':'http://dummy.com'}
mcu=ET.parse(mcu_xml).getroot()
st={}  # position -> (name, type, signals)
for p in mcu.findall('m:Pin',ns):
    st[int(p.get('Position'))]=(p.get('Name'),p.get('Type'),[s.get('Name') for s in p.findall('m:Signal',ns)])
# AF numbers from the GPIO modes file
g=ET.parse(gpio_xml).getroot()
af={}
for gp in g.findall('m:GPIO_Pin',ns):
    pn=gp.get('Name')
    for ps in gp.findall('m:PinSignal',ns):
        for sp in ps.findall('m:SpecificParameter',ns):
            if sp.get('Name')=='GPIO_AF':
                v=sp.find('m:PossibleValue',ns).text
                af[(pn,ps.get('Name'))]=v
need={'CSX':'FMC_NE1','DCX':'FMC_A16','/MCU/FMC_NWE':'FMC_NWE','RDX':'FMC_NOE',
 'QSPI_CLK':'QUADSPI_CLK','QSPI_NCS':'QUADSPI_BK1_NCS','QSPI_IO0':'QUADSPI_BK1_IO0','QSPI_IO1':'QUADSPI_BK1_IO1',
 'QSPI_IO2':'QUADSPI_BK1_IO2','QSPI_IO3':'QUADSPI_BK1_IO3','I2C1_SCL':'I2C1_SCL','I2C1_SDA':'I2C1_SDA',
 'PI_RXD':'USART2_TX','PI_TXD':'USART2_RX','/MCU/U1_TX':'USART1_TX','/MCU/U1_RX':'USART1_RX',
 'USB_D-':'USB_OTG_FS_DM','USB_D+':'USB_OTG_FS_DP','/MCU/SWDIO':'DEBUG_JTMS-SWDIO','/MCU/SWCLK':'DEBUG_JTCK-SWCLK',
 '/MCU/SWO':'DEBUG_JTDO-SWO','/MCU/HSE_IN':'RCC_OSC_IN','/MCU/HSE_OUT':'RCC_OSC_OUT','/MCU/LSE_IN':'RCC_OSC32_IN',
 '/MCU/LSE_OUT':'RCC_OSC32_OUT','CC1_ADC':'ADC1_INP4','CC2_ADC':'ADC1_INP8','VBAT_SENSE':'ADC1_INP10',
 '/MCU/PA8_MCO1':'RCC_MCO_1','KEY_POWER':'PWR_WKUP1'}
for i in range(16): need[f'DB{i}']=f'FMC_D{i}'
bad=0
print("pos  ST name     net               needs              result")
for line in open(pins_tsv):
    pos,func,net=line.rstrip('\n').split('\t'); pos=int(pos)
    name,typ,sigs=st[pos]
    kname=func.rsplit('_',1)[0]
    msg=''
    if not name.startswith(kname):
        msg+=f' NAME MISMATCH (KiCad {kname})'; bad+=1
    req=need.get(net)
    if req:
        if req in sigs:
            msg+=f" OK {af.get((name,req),'')}"
        else:
            msg+=f' NOT AVAILABLE; pin has {[s for s in sigs if s.split("_")[0] in req.split("_")[0]]}'; bad+=1
    print(f"{pos:3}  {name:10} {typ:6} {net:18} {req or '':18}{msg}")
print("problems:",bad)
sys.exit(1 if bad else 0)
