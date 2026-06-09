# ---
# jupyter:
#   jupytext:
#     formats: py:percent
#     text_representation:
#       extension: .py
#       format_name: percent
#       format_version: '1.3'
#       jupytext_version: 1.19.1
#   kernelspec:
#     display_name: Python 3 (ipykernel)
#     language: python
#     name: python3
# ---

# %%
import numpy as np
import matplotlib.pyplot as plt

# %%
# %matplotlib widget

# %%
X0 = 0.05 # The peak log_x
POWER = 1.2
DISS_A = 1 / np.pow(X0, POWER)
DISS_MUL = np.e / np.pow(X0, POWER)
#base_center = "abs" # "abs", "square"
#base_extremes = "exp" # "exp", "gauss"

# The old function
#def diss(log_x):
#    global base_center, base_extremes, X0
#    match base_center:
#        case "abs":
#            res = np.abs(log_x) / X0
#            a = 1
#        case "square":
#            res = log_x*log_x / (X0*X0)
#            a = 2
#    print(res)
#    match base_extremes:
#        case "exp":
#            a *= 1 / X0
#            return res * np.exp(-a * np.abs(log_x)) / np.exp(-a * X0)
#        case "gauss":
#            a *= 0.5 / (X0*X0)
#            return res * np.exp(-a * log_x*log_x) / np.exp(-a * X0 * X0)

def diss(log_x):
    global POWER, DISS_A, DISS_MUL
    logx_pow = np.pow(np.abs(log_x), POWER)
    return DISS_MUL * logx_pow * np.exp(-DISS_A * logx_pow)


# %% [markdown]
# $$\frac{\mathrm{d}x e^{-ax}}{\mathrm{d}x} = e^{-ax} - axe^{-ax} = 0$$
#
# $$e^{-ax} \left(1 - ax\right) = 0$$
#
# $$a = \frac{1}{x}$$
#
# <hr/>
#
# $$\frac{\mathrm{d}x^2 e^{-ax}}{\mathrm{d}x} = 2xe^{-ax} - ax^2e^{-ax} = 0$$
#
# $$xe^{-ax}\left(2 - ax\right) = 0$$
#
# $$a = \frac{2}{x}$$
#
# <hr/>
#
# $$\frac{\mathrm{d}x e^{-ax^2}}{\mathrm{d}x} = e^{-ax^2} - 2ax^2e^{-ax^2} = 0$$
#
# $$e^{-ax^2}\left(1 - 2ax^2\right) = 0$$
#
# $$a = \frac{1}{2x^2}$$
#
# <hr/>
#
# $$\frac{\mathrm{d}x^2 e^{-ax^2}}{\mathrm{d}x} = 2xe^{-ax^2} - 2ax^3e^{-ax^2} = 0$$
#
# $$2xe^{-ax^2}\left(1 - ax^2\right) = 0$$
#
# $$a = \frac{1}{x^2}$$
#
# <hr/>
#
# $$0 = \frac{\mathrm{d} e^{-ax^2} (1 - e^{-bx^2})}{\mathrm{d}x} = -2axe^{-ax^2} \cdot (1 - e^{-bx^2}) + e^{-ax^2} \cdot 2bxe^{-bx^2}$$
#
# $$0 = -2axe^{-ax^2} + 2axe^{-ax^2 - bx^2} + 2bxe^{-ax^2 - bx^2}$$
#
# Ignore the root at $x = 0$, divide by $x$. $A := e^{-ax^2} \neq 0; B := e^{-bx^2} \neq 0$
#
# $$0 = -aA + aAB + bAB$$
#
# Divide by $A \neq 0$
#
# $$a = B(a + b)$$
#
# $$\frac{a}{a + b} = e^{-bx^2}$$
#
# $$\frac{\ln(a) - \ln(a + b)}{-b} = x^2$$
#
# $$x = \pm \sqrt{\frac{\ln(a + b) - \ln{a}}{b}}$$
#
# We want
#
# $$\sqrt{\frac{\ln(a + b) - \ln{a}}{b}} = \frac{1}{2}$$
#
# $$\frac{\ln(\frac{a + b}{a})}{b} = \frac{1}{4}$$
#
# $$\ln(\frac{a + b}{a}) = \frac{b}{4}$$
#
# $$\frac{a + b}{a} = \sqrt[4]{e^b}$$
#
# $$b = a\left(\sqrt[4]{e^b} - 1\right)$$
#
# $$a = \frac{b}{\sqrt[4]{e^b} - 1}$$

# %%
plt.close("all")
log_x = np.linspace(-2, 2, 1024*4, endpoint = False) # Log base 2
plt.plot(log_x, diss(log_x), c = "#080")
plt.show()

# %%
res = np.zeros_like(log_x)

COEFS = [1, 0.5372647937, 0.2991416025, 0.3537194942, 0.1244636037, 0.08742106541, 0.03609561366, 0.02132968543]

for i in range(8):
    for j in range(8):
        res += diss(log_x + np.log2((i+1) / (j+1))) * np.sqrt(COEFS[i] * COEFS[j])

diss_max = np.max(res)

# %%
plt.close("all")
plt.plot(log_x, res / diss_max)

for i in range(13):
    plt.plot([i / 12, i / 12], [0, 1], c = "#000", alpha = 0.5)

plt.show()

# %%
res = np.zeros(32 * 12 + 1)
log_x_semitones = np.arange(32 * 12 + 1) / 12 - 16

COEFS = [1, 0.5372647937, 0.2991416025, 0.3537194942, 0.1244636037, 0.08742106541, 0.03609561366, 0.02132968543]

for i in range(8):
    for j in range(8):
        res += diss(log_x_semitones + np.log2((i+1) / (j+1))) * np.sqrt(COEFS[i] * COEFS[j])

plt.close("all")
plt.bar(log_x_semitones, res / diss_max, width = 0.8/12)

plt.show()

# %%
res

# %%
(res / diss_max).astype(np.float32).tofile("dissonance_wellTemperament_16octaves.bin")

# %%

# %%

# %%

# %%

# %%

# %%

# %%

# %%

# %%

# %%

# %%
