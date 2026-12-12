import matplotlib.pyplot as plt

def lire(nom):
    t, mag, gmag, etat = [], [], [], []
    for ligne in open(nom, encoding="utf-8", errors="ignore"):
        p = ligne.strip().split(",")
        if len(p) == 7 and p[0].isdigit():
            t.append(int(p[0]) / 1000)
            mag.append(float(p[4]))
            gmag.append(float(p[5]))
            etat.append(int(p[6]))
    return t, mag, gmag, etat

for nom in ["repos", "secousse", "chute"]:
    t, mag, gmag, etat = lire(nom + ".csv")

    fig, ax = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    fig.suptitle("Enregistrement : " + nom)

    ax[0].plot(t, mag, color="tab:blue")
    ax[0].axhline(2.5, color="red", linestyle="--", label="seuil d'impact 2,5 g")
    ax[0].set_ylabel("Accélération (g)")
    ax[0].legend()

    ax[1].plot(t, gmag, color="tab:orange")
    ax[1].set_ylabel("Gyroscope (°/s)")

    ax[2].step(t, etat, where="post", color="tab:green")
    ax[2].set_ylabel("État (0 à 3)")
    ax[2].set_yticks([0, 1, 2, 3])
    ax[2].set_xlabel("Temps (s)")

    plt.tight_layout()
    plt.savefig("courbe_" + nom + ".png", dpi=150)
    plt.close()

print("Terminé : 3 images créées")