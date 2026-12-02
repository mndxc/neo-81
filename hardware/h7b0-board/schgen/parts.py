"""Part data from BOM_DRAFT.md. MPN/manufacturer of the Basic passives come from the datasheet
URLs in the CDFER JLCPCB KiCad library (v2025.07.18, _reference/kicad-libs/third-party)."""
LCSCDS = 'https://www.lcsc.com/datasheet/'
J = 'https://www.lcsc.com/datasheet/lcsc_datasheet_'

# LCSC -> (MPN, Manufacturer, Datasheet URL)
P = {
    'C1525': ('CL05B104KO5NNNC', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL05B104KO5NNNC_C1525.pdf'),
    'C19666': ('CL10A475KO8NNNC', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL10A475KO8NNNC_C19666.pdf'),
    'C23630': ('CL10A225KO8NNNC', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL10A225KO8NNNC_C23630.pdf'),
    'C1015': ('GZ2012D101TF', 'Sunlord', J + '2310301640_Sunlord-GZ2012D101TF_C1015.pdf'),
    'C15849': ('CL10A105KB8NNNC', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL10A105KB8NNNC_C15849.pdf'),
    'C14663': ('CC0603KRX7R9BB104', 'YAGEO', J + '2211101700_YAGEO-CC0603KRX7R9BB104_C14663.pdf'),
    'C25804': ('0603WAF1002T5E', 'UNI-ROYAL', J + '2206010045_UNI-ROYAL-Uniroyal-Elec-0603WAF1002T5E_C25804.pdf'),
    'C23140': ('0603WAF330JT5E', 'UNI-ROYAL', J + '2206010116_UNI-ROYAL-Uniroyal-Elec-0603WAF330JT5E_C23140.pdf'),
    'C115962': ('X50328MSB2GI', 'YXC', J + '2403291504_YXC-Crystal-Oscillators-X50328MSB2GI_C115962.pdf'),
    'C1658': ('0603CG300J500NT', 'FH (Guangdong Fenghua)', J + '2304140030_FH--Guangdong-Fenghua-Advanced-Tech-0603CG300J500NT_C1658.pdf'),
    'C32346': ('Q13FC13500004', 'Seiko Epson', J + '2404180925_Seiko-Epson-Q13FC13500004_C32346.pdf'),
    'C6554955': ('FC-135R 32.7680KA-A3', 'Seiko Epson', 'https://www.lcsc.com/datasheet/C6554955.pdf'),
    'C1634': ('CL10C100JB8NNNC', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL10C100JB8NNNC_C1634.pdf'),
    'C15850': ('CL21A106KAYNNNE', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL21A106KAYNNNE_C15850.pdf'),
    'C1622': ('CL10B473KB8NNNC', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL10B473KB8NNNC_C1622.pdf'),
    'C19702': ('CL10A106KP8NNNC', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL10A106KP8NNNC_C19702.pdf'),
    'C21190': ('0603WAF1001T5E', 'UNI-ROYAL', J + '2206010130_UNI-ROYAL-Uniroyal-Elec-0603WAF1001T5E_C21190.pdf'),
    'C2286': ('KT-0603R', 'Hubei KENTO Elec', J + '1810231112_Hubei-KENTO-Elec-KT-0603R_C2286.pdf'),
    'C23137': ('0603WAF3303T5E', 'UNI-ROYAL', J + '2206010116_UNI-ROYAL-Uniroyal-Elec-0603WAF3303T5E_C23137.pdf'),
    'C23242': ('0603WAF7502T5E', 'UNI-ROYAL', J + '2206010100_UNI-ROYAL-Uniroyal-Elec-0603WAF7502T5E_C23242.pdf'),
    'C45783': ('CL21A226MAQNNNE', 'Samsung Electro-Mechanics', J + '2304140030_Samsung-Electro-Mechanics-CL21A226MAQNNNE_C45783.pdf'),
    'C23178': ('0603WAF4703T5E', 'UNI-ROYAL', J + '2206010116_UNI-ROYAL-Uniroyal-Elec-0603WAF4703T5E_C23178.pdf'),
    'C23196': ('0603WAF5102T5E', 'UNI-ROYAL', J + '2206010116_UNI-ROYAL-Uniroyal-Elec-0603WAF5102T5E_C23196.pdf'),
    'C25803': ('0603WAF1003T5E', 'UNI-ROYAL', J + '2206010045_UNI-ROYAL-Uniroyal-Elec-0603WAF1003T5E_C25803.pdf'),
    'C23186': ('0603WAF5101T5E', 'UNI-ROYAL', J + '2206010116_UNI-ROYAL-Uniroyal-Elec-0603WAF5101T5E_C23186.pdf'),
    'C23254': ('0603WAF8202T5E', 'UNI-ROYAL', J + '2206010100_UNI-ROYAL-Uniroyal-Elec-0603WAF8202T5E_C23254.pdf'),
    'C97521': ('W25Q128JVSIQ', 'Winbond', J + '1811142111_Winbond-Elec-W25Q128JVSIQ_C97521.pdf'),
    # ICs, magnetics, connectors: MPN as BOM_DRAFT gives it
    'C730183': ('STM32H743VGT6', 'STMicroelectronics', 'https://www.st.com/resource/en/datasheet/stm32h743vg.pdf'),
    'C167865': ('FNR4030S1R0MT', 'cjiang (Changjiang Microelectronics)', LCSCDS + 'C167865.pdf'),
    'C20542': ('RT8059GJ5', 'Richtek', LCSCDS + 'C20542.pdf'),
    'C135262': ('SMNR4020-2.2UH', 'SXN', LCSCDS + 'C135262.pdf'),
    'C80200': ('BQ25895RTWR', 'Texas Instruments', 'https://www.ti.com/lit/ds/symlink/bq25895.pdf'),
    'C22787': ('0603WAF1200T5E', 'UNI-ROYAL', J + '2206010130_UNI-ROYAL-Uniroyal-Elec-0603WAF1200T5E_C22787.pdf'),
    'C15127': ('AO3401A', 'Alpha & Omega Semicon', J + '2412061733_Alpha---Omega-Semicon-AO3401A_C15127.pdf'),
    'C8545': ('2N7002', 'Jiangsu Changjing Electronics', J + '2304140030_Jiangsu-Changjing-Electronics-Technology-Co---Ltd--2N7002_C8545.pdf'),
    'C165948': ('TYPE-C-31-M-12', 'Korean Hroparts Elec', LCSCDS + 'C165948.pdf'),
    'C138714': ('TPD4E05U06DQAR', 'Texas Instruments', 'https://www.ti.com/lit/ds/symlink/tpd4e05u06.pdf'),
    'C295747': ('S2B-PH-SM4-TB(LF)(SN)', 'JST', LCSCDS + 'C295747.pdf'),
    'C401007': ('AW9364DNR', 'Awinic', 'https://datasheet.lcsc.com/datasheet/pdf/8c5ae30172767f1f924421fef9e41c88.pdf?productCode=C401007'),
    'C2856812': ('FPC-05F-40PH20', 'XUNPU', LCSCDS + 'C2856812.pdf'),
    'C81598': ('1N4148W', 'ST(Semtech)', J + '1811061725_ST-Semtech-1N4148W_C81598.pdf'),
}

FP = {
    'C0402': 'Capacitor_SMD:C_0402_1005Metric',
    'C0603': 'Capacitor_SMD:C_0603_1608Metric',
    'C0805': 'Capacitor_SMD:C_0805_2012Metric',
    'R0603': 'Resistor_SMD:R_0603_1608Metric',
    'L0805': 'Inductor_SMD:L_0805_2012Metric',
    'LED0603': 'LED_SMD:LED_0603_1608Metric',
    'SOD123': 'Diode_SMD:D_SOD-123',
    'TP': 'TestPoint:TestPoint_Pad_D1.5mm',
}


def info(lcsc):
    mpn, mfr, ds = P[lcsc]
    return dict(lcsc=lcsc, mpn=mpn, mfr=mfr, ds=ds)
