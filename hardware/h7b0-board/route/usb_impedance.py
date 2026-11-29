"""USB D+/D- differential impedance on the JLC06161H-3313 stackup: 2D finite-difference field solver
(Laplace, energy method, odd/even modes, half domain with the symmetry plane at x = 0). Written 2026-11-29
for routing stage 3; results are in ROUTING_PLAN.md "Stage 1 layer plan" and IC_GUIDE.md §10.

Needs only numpy (system python3, not KiCad's). Each case takes ~1-2 min.
  python3 route/usb_impedance.py b 0.15,0.16,0.015,0.02    # B.Cu over In4: width,gap,mask_thickness,etch (mm)
  python3 route/usb_impedance.py in2 0.12,0.20             # In2 between In3 (0.1088 mm) and In1 (0.55 mm): width,gap
Checks done: a single B.Cu trace (gap 2 mm) gives 54.9 ohm vs Hammerstad-Jensen 56.3 ohm; a 2x coarser grid
changes Zdiff by 0.2 %.
Results (2026-11-29): B.Cu 0.15/0.16 -> 96.5 ohm bare, 90.8 with 15 um mask, 93.9 with mask + 20 um etch;
B.Cu 0.2/0.2 -> 84.1; In2 0.15/0.16 -> 83.3, In2 0.12/0.20 -> 95.0, In2 0.10/0.20 -> 102.0.
"""
import numpy as np, sys
c0=299792458.0; e0=8.8541878128e-12
def solve(w,s,h,t,er,mask_t=0.0,mask_er=3.8,etch=0.0,mode='odd',d=0.0025,X=1.2,Y=0.7,eps_on=True):
    nx=int(round(X/d)); ny=int(round(Y/d))
    xc=(np.arange(nx)+0.5)*d; yc=(np.arange(ny)+0.5)*d          # cell centres
    XC,YC=np.meshgrid(xc,yc,indexing='ij')
    eps=np.ones((nx,ny))
    if eps_on:
        eps[YC<h]=er
    # conductor (trapezoid) as node mask; nodes at i*d, j*d
    xn=np.arange(nx+1)*d; yn=np.arange(ny+1)*d
    XN,YN=np.meshgrid(xn,yn,indexing='ij')
    x0=s/2; x1=s/2+w
    frac=(YN-h)/t
    lo=x0+etch/2*frac; hi=x1-etch/2*frac
    cond=(YN>=h-1e-9)&(YN<=h+t+1e-9)&(XN>=lo-1e-9)&(XN<=hi+1e-9)
    if eps_on and mask_t>0:
        # conformal mask: cells within mask_t of the dielectric top or the conductor, above h
        from numpy import maximum
        top=h+np.where((XC>=x0-mask_t)&(XC<=x1+mask_t), t, 0)   # approximate conformal: over trace region top=h+t
        inmask=(YC>=h)&(YC<top+mask_t)
        # cells beside the trace sides up to h+t+mask_t within mask_t in x
        eps[inmask & (eps<mask_er)]=mask_er
    V=np.zeros((nx+1,ny+1)); V[cond]=1.0
    fixed=cond.copy(); fixed[:,0]=True                   # ground plane y=0
    if mode=='odd': fixed[0,:]=True                      # electric wall at symmetry plane
    # edge permittivities: x-edges between node (i,j)-(i+1,j): average of cells (i,j-1),(i,j)
    ep=np.pad(eps,((0,0),(1,1)),mode='edge')  # shape nx, ny+2
    ex=0.5*(ep[:,:-1]+ep[:,1:])                 # nx, ny+1  (edge i..i+1 at row j)
    epp=np.pad(eps,((1,1),(0,0)),mode='edge')
    ey=0.5*(epp[:-1,:]+epp[1:,:])               # nx+1, ny
    # Neumann boundaries: zero-weight edges outside domain
    wE=np.zeros_like(V); wW=np.zeros_like(V); wN=np.zeros_like(V); wS=np.zeros_like(V)
    wE[:-1,:]=ex; wW[1:,:]=ex; wN[:,:-1]=ey; wS[:,1:]=ey
    if mode=='even':
        wW[0,:]=0
    tot=wE+wW+wN+wS; tot[tot==0]=1
    free=~fixed
    I,J=np.meshgrid(np.arange(nx+1),np.arange(ny+1),indexing='ij')
    red=free&((I+J)%2==0); blk=free&((I+J)%2==1)
    om=1.97
    for it in range(20000):
        Vold=V.copy() if it%200==0 else None
        for m in (red,blk):
            Vp=np.zeros_like(V)
            Vp[:-1,:]+=wE[:-1,:]*V[1:,:]; Vp[1:,:]+=wW[1:,:]*V[:-1,:]
            Vp[:,:-1]+=wN[:,:-1]*V[:,1:]; Vp[:,1:]+=wS[:,1:]*V[:,:-1]
            Vn=Vp/tot
            V[m]+=om*(Vn[m]-V[m])
        if Vold is not None and it>0 and np.max(np.abs(V-Vold))<1e-7: break
    dVx=V[1:,:]-V[:-1,:]; dVy=V[:,1:]-V[:,:-1]
    W=np.sum(ex*dVx**2)+np.sum(ey*dVy**2)
    return e0*W  # capacitance per metre of ONE trace (half domain)
def Z(w,s,h,t,er,**k):
    out={}
    for mode in ('odd','even'):
        C=solve(w,s,h,t,er,mode=mode,**k); C0=solve(w,s,h,t,er,mode=mode,eps_on=False,**{kk:v for kk,v in k.items() if kk not in('mask_t','mask_er')})
        out[mode]=(1/(c0*np.sqrt(C*C0)), C/C0)
    zo,eo=out['odd']; ze,ee=out['even']
    return 2*zo, zo, ze, eo, ee

# ---- In2 stripline ----
def solve_in2(w,s,mode,eps_on,d=0.002,X=1.2):
    hp=0.1088; t=0.0152; H=hp+t+0.55
    nx=int(round(X/d)); ny=int(round(H/d))
    yc=(np.arange(ny)+0.5)*d
    eps=np.ones((nx,ny))
    if eps_on:
        eps[:, yc< hp+t]=4.16; eps[:, yc>=hp+t]=4.6
    xn=np.arange(nx+1)*d; yn=np.arange(ny+1)*d
    XN,YN=np.meshgrid(xn,yn,indexing='ij')
    cond=(YN>=hp-1e-9)&(YN<=hp+max(t,d)+1e-9)&(XN>=s/2-1e-9)&(XN<=s/2+w+1e-9)
    V=np.zeros((nx+1,ny+1)); V[cond]=1
    fixed=cond.copy(); fixed[:,0]=True; fixed[:,-1]=True
    if mode=='odd': fixed[0,:]=True
    ep=np.pad(eps,((0,0),(1,1)),mode='edge'); ex=0.5*(ep[:,:-1]+ep[:,1:])
    epp=np.pad(eps,((1,1),(0,0)),mode='edge'); ey=0.5*(epp[:-1,:]+epp[1:,:])
    wE=np.zeros_like(V); wW=np.zeros_like(V); wN=np.zeros_like(V); wS=np.zeros_like(V)
    wE[:-1,:]=ex; wW[1:,:]=ex; wN[:,:-1]=ey; wS[:,1:]=ey
    tot=wE+wW+wN+wS; tot[tot==0]=1
    I,J=np.meshgrid(np.arange(nx+1),np.arange(ny+1),indexing='ij'); free=~fixed
    red=free&((I+J)%2==0); blk=free&((I+J)%2==1)
    for it in range(30000):
        Vold=V.copy() if it%200==0 else None
        for m in (red,blk):
            Vp=np.zeros_like(V)
            Vp[:-1,:]+=wE[:-1,:]*V[1:,:]; Vp[1:,:]+=wW[1:,:]*V[:-1,:]
            Vp[:,:-1]+=wN[:,:-1]*V[:,1:]; Vp[:,1:]+=wS[:,1:]*V[:,:-1]
            V[m]+=1.97*(Vp[m]/tot[m]-V[m])
        if Vold is not None and it>0 and np.max(np.abs(V-Vold))<1e-7: break
    dVx=V[1:,:]-V[:-1,:]; dVy=V[:,1:]-V[:,:-1]
    return e0*(np.sum(ex*dVx**2)+np.sum(ey*dVy**2))

if __name__ == '__main__':
    kind = sys.argv[1]
    for a in sys.argv[2:]:
        v = [float(x) for x in a.split(',')]
        if kind == 'b':
            w, s, mt, et = v
            zd, zo, ze, eo, ee = Z(w, s, 0.0994, 0.035, 4.1, mask_t=mt, etch=et)
            print(f'B.Cu w={w} s={s} mask={mt} etch={et}: Zdiff={zd:.1f} Zodd={zo:.1f} Zeven={ze:.1f} eeff_odd={eo:.2f}')
        else:
            w, s = v
            C = solve_in2(w, s, 'odd', True); C0 = solve_in2(w, s, 'odd', False)
            zo = 1 / (c0 * np.sqrt(C * C0))
            print(f'In2 w={w} s={s}: Zdiff={2*zo:.1f} eeff={C/C0:.2f}')
