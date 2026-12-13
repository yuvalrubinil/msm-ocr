"""What the dataset is made from, and where to download it. generate_dataset.py fetches it all by itself.

    python sources.py            download whatever is missing, into assets/dataset/sources/
    python sources.py --verify   also check every file's checksum, and download again the ones that are wrong

Everything is pinned to one version and checked against its SHA-256, so the dataset never changes under us.
A file that's already there isn't downloaded again. See docs/dataset.md.
"""
import argparse, hashlib, shutil, tarfile, urllib.request
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4] / "assets/dataset/sources"


@dataclass(frozen=True)
class Download:
    dest: str          # under sources/
    url: str
    sha256: str        # of the file, or of the archive if `member` is set
    member: str = ""   # take only this file out of a .tar archive
    member_sha256: str = ""


# EMNIST Digits, handwritten 0-9. https://www.nist.gov/itl/products-and-services/emnist-dataset
# License: not confirmed (NIST publishes no terms that we found): confirm before shipping a model.
EMNIST = Download("emnist/gzip.zip", "https://biometrics.nist.gov/cs_links/EMNIST/gzip.zip",
                  "fb9bb67e33772a9cc0b895e4ecf36d2cf35be8b709693c3564cea2a019fcda8e")

# HASYv2, handwritten math symbols; we use + × /. https://zenodo.org/records/259444. License: ODbL.
HASY = Download("hasy/HASYv2.tar.bz2", "https://zenodo.org/records/259444/files/HASYv2.tar.bz2",
                "7c3ffe709e8c2b83f6ab7d8afc79f7b5f46421657981b1752d22a0ed0052aa2d")

# MathWriting, handwritten math expressions as pen strokes, by Google; we use digits and + × ÷ / ( ) < > ≈ ?.
# https://github.com/google-research/mathwriting. License: CC BY-NC-SA 4.0, non-commercial only (see docs/dataset.md).
MATHWRITING = Download("mathwriting/mathwriting-2024.tgz", "https://storage.googleapis.com/mathwriting_data/mathwriting-2024.tgz",
                       "f1977f120b0efa8abf715ac544b0596b213b099133da99b5e64f946730929269")

# Google Fonts, pinned to one commit. License: OFL.
_GOOGLE = "https://raw.githubusercontent.com/google/fonts/0971bed9ebd93c249db44ee5a31ec097da47fe24/ofl"

# Handwriting-style fonts, in sorted order.
HAND_FONTS = [Download(f"fonts/hand/{name}.ttf", f"{_GOOGLE}/{folder}/{file}.ttf", sha) for name, folder, file, sha in (
    ("ArchitectsDaughter-Regular", "architectsdaughter", "ArchitectsDaughter-Regular", "6159718a08898e34bc1cb7354086141a5f9a70b73e54dbec27ead0d59a697359"),
    ("Caveat", "caveat", "Caveat%5Bwght%5D", "0bdb6b660482d31531b3945849fba5916b3ef8695da7024a9e6b9ee3c4157988"),
    ("CoveredByYourGrace", "coveredbyyourgrace", "CoveredByYourGrace", "8a7e5687a4f9aad95243eb28cdc624009a335e0de5175113bc5f1348a4d67fd7"),
    ("Delius-Regular", "delius", "Delius-Regular", "c0fd66626926b637d64eb13de013b3318dbd72cdf92c33e41a29a03828bab6f6"),
    ("Gaegu-Regular", "gaegu", "Gaegu-Regular", "aa52c98336f7c62e2896fc8b12b56a75d5b476d88a2f104b0980f4f7ce0adfc3"),
    ("GloriaHallelujah", "gloriahallelujah", "GloriaHallelujah", "eb59f2762ce8785a292bebb2af3b3e6aa21454913d791f5f25441d1d57ead9fc"),
    ("Handlee-Regular", "handlee", "Handlee-Regular", "7b99c0f291b5d52e06c66498a1d0dd6dff45a32e32d13be089c60d2d8dc00445"),
    ("IndieFlower-Regular", "indieflower", "IndieFlower-Regular", "ccc94b22b156e9c5dfe50fd051f01b097600b252c24473e624bb43a143140a94"),
    ("Kalam-Regular", "kalam", "Kalam-Regular", "57cecb63d4608019371954274ae1d8c397764debd5b19d4a33c1efa4dc923c0b"),
    ("LovedbytheKing", "lovedbytheking", "LovedbytheKing", "1d2fce705c902a0c47264992e698ce76336013458f0612cc68917025ca6fcfb3"),
    ("Mali-Regular", "mali", "Mali-Regular", "e3212f0f9be130743d32a4f174b7d79628daa5db0d72ca4c63c799ae465597bb"),
    ("Neucha", "neucha", "Neucha", "7927bd6ce090fa032857dcbc3ad0e8b765c462d0a72a8779068132496b4e087d"),
    ("NothingYouCouldDo", "nothingyoucoulddo", "NothingYouCouldDo", "1daf8cf79076bf59c5a9117b5efd6ecea35e57a05ef127fe4f95b072b8a5245d"),
    ("OvertheRainbow", "overtherainbow", "OvertheRainbow", "62a232ccaa3f1a0b575947a88d1355c5e4c55f5e0ce65307ab91ea958915c3d3"),
    ("PatrickHand-Regular", "patrickhand", "PatrickHand-Regular", "0f173b3e6cb6d1af25babf7f0057c5ac4ee11f9992b0469bb817e967ef4ad0fc"),
    ("ReenieBeanie", "reeniebeanie", "ReenieBeanie", "0ea608aa325bf9e11c9590cc0b63dcf7cd215e270784f1ebbe6fad4927b31ff8"),
    ("ShadowsIntoLight", "shadowsintolight", "ShadowsIntoLight", "1347863151acdc00fa281daaba1a3543dbce5870b55f9cf7479a15bb84007681"),
    ("SwankyandMooMoo", "swankyandmoomoo", "SwankyandMooMoo", "a745effa8961790717966f7c69d96756a7abe2d334a08be333a656b7c54b627f"),
    ("Zeyada", "zeyada", "Zeyada", "09f23d0d78b6e166ddb8480793bb550ab4c2aaf6602eda47a394fee93d2a9667"),
)]

_URW = "https://raw.githubusercontent.com/ArtifexSoftware/urw-base35-fonts/20200910/fonts"  # License: AGPL with a font exception
_CTAN = "https://mirrors.ctan.org/fonts"  # TeX Gyre and Latin Modern. License: GUST Font License
_LIBERATION = ("https://github.com/liberationfonts/liberation-fonts/files/7261482/liberation-fonts-ttf-2.1.5.tar.gz",
               "7191c669bf38899f73a2094ed00f7b800553364f90e2637010a69c0e268f25d0")  # License: OFL
_DEJAVU = ("https://github.com/dejavu-fonts/dejavu-fonts/releases/download/version_2_37/dejavu-fonts-ttf-2.37.tar.bz2",
           "fa9ca4d13871dd122f61258a80d01751d603b4d3ee14095d65453b4e846e17d7")  # License: free (Bitstream Vera)

# Printed fonts. The order matters: of every 5, the 4th goes to val and the 5th to test (see generate_dataset.py).
# The second 10 are there so the CNN knows the look of the common ones: Times (Nimbus Roman), Helvetica and Arial
# (Nimbus Sans), Palatino, Bookman, Avant Garde, and LaTeX's own. Without a Times in train, its 1 with a flag and a foot
# was rejected.
PRINT_FONTS = [
    Download("fonts/print/Carlito-Regular.ttf", f"{_GOOGLE}/carlito/Carlito-Regular.ttf", "f6418f708baede9789daef5d458c0f53d2a888af9820e8062934e504fedc6595"),
    Download("fonts/print/NotoSans.ttf", f"{_GOOGLE}/notosans/NotoSans%5Bwdth,wght%5D.ttf", "bfb7bb691513f12e734dc346c03a03f784912432d7e3fa8e56efcf906fe86b3d"),
    Download("fonts/print/NotoSerif.ttf", f"{_GOOGLE}/notoserif/NotoSerif%5Bwdth,wght%5D.ttf", "4d8e6761424656867019081a1a01336f3cb086982682698714054fc33f782713"),
    Download("fonts/print/LiberationSans-Regular.ttf", *_LIBERATION, "liberation-fonts-ttf-2.1.5/LiberationSans-Regular.ttf",
             "76d04c18ea243f426b7de1f3ad208e927008f961dc5945e5aad352d0dfde8ee8"),
    Download("fonts/print/LiberationSerif-Regular.ttf", *_LIBERATION, "liberation-fonts-ttf-2.1.5/LiberationSerif-Regular.ttf",
             "058ea80864aef09a23f45cbec2bb5400bc3dfbdea01c3f10538a21fcb497fb74"),
    Download("fonts/print/Lato-Regular.ttf", f"{_GOOGLE}/lato/Lato-Regular.ttf", "d636e4683231f931eda222d588e944d082bfd3bdba02f928bee461c0f185b251"),
    Download("fonts/print/DejaVuSans.ttf", *_DEJAVU, "dejavu-fonts-ttf-2.37/ttf/DejaVuSans.ttf",
             "7da195a74c55bef988d0d48f9508bd5d849425c1770dba5d7bfc6ce9ed848954"),
    Download("fonts/print/DejaVuSerif.ttf", *_DEJAVU, "dejavu-fonts-ttf-2.37/ttf/DejaVuSerif.ttf",
             "42d1edeb7952f31b1f96d767ed7030b08a39e0c372b0071641518864e2bffb51"),
    Download("fonts/print/C059-Roman.otf", f"{_URW}/C059-Roman.otf", "e00cc7b88f0cf25ae43f0e48de39d0043fe042b55719a3ac32669ab3369542ec"),
    Download("fonts/print/texgyretermes-regular.otf", f"{_CTAN}/tex-gyre/opentype/texgyretermes-regular.otf",
             "cc3fe7c707b81428d23d54df3eadd9228a2bf6a4d43125d94df56f5f63134659"),
    Download("fonts/print/NimbusRoman-Regular.otf", f"{_URW}/NimbusRoman-Regular.otf", "fd41669443616a7ae890c42e53a58f47fa24a940fd1e367acaff665cf5b6e9d8"),
    Download("fonts/print/NimbusSans-Regular.otf", f"{_URW}/NimbusSans-Regular.otf", "7c25be4d78155523080ab85b10277150657ff7dabbcad7037bdd536c9b6d0d08"),
    Download("fonts/print/P052-Roman.otf", f"{_URW}/P052-Roman.otf", "f054a7389d8d0e9f4c5f7b4c21feb7e2b14bec8004a1e92778a78d149524eea9"),
    Download("fonts/print/texgyreheros-regular.otf", f"{_CTAN}/tex-gyre/opentype/texgyreheros-regular.otf",
             "6ae1a09d5a940367b7aaaa91ee8bd8a2c333bfe193e7096e23f931357d62081f"),
    Download("fonts/print/texgyrebonum-regular.otf", f"{_CTAN}/tex-gyre/opentype/texgyrebonum-regular.otf",
             "8ad5a53ae61d710fe1773f4ecc7fdf6dde7df1df59faa4492a24def95077d6b3"),
    Download("fonts/print/lmroman10-regular.otf", f"{_CTAN}/lm/fonts/opentype/public/lm/lmroman10-regular.otf",
             "1aa18cfefa58132c52ce5de70db1fd1154201c19cd2b2cdaffba4906a33e6852"),
    Download("fonts/print/URWGothic-Book.otf", f"{_URW}/URWGothic-Book.otf", "04318316cee29950805110c9c8949eea189ef5575132881f4d4d7e03e5299903"),
    Download("fonts/print/URWBookman-Light.otf", f"{_URW}/URWBookman-Light.otf", "7b1bc8e6a16cef53785ce03d4848f8971f3ba38cd9e266e4786a50e08bd9235b"),
    Download("fonts/print/texgyrepagella-regular.otf", f"{_CTAN}/tex-gyre/opentype/texgyrepagella-regular.otf",
             "44e64260716d8f2bbe412baa1ee99b7c995190ac4573177c24def0b9200438c7"),
    Download("fonts/print/texgyreadventor-regular.otf", f"{_CTAN}/tex-gyre/opentype/texgyreadventor-regular.otf",
             "ee265c1c9728be9491c7f0d7fcdcb2f97bc35040a6dc1f9815265cee333e155b"),
]

ALL = [EMNIST, HASY, MATHWRITING, *HAND_FONTS, *PRINT_FONTS]


def path(d, root=None):
    return (root or ROOT) / d.dest


def _sha256(data_or_path):
    h = hashlib.sha256()
    if isinstance(data_or_path, Path):
        with open(data_or_path, "rb") as f:
            for block in iter(lambda: f.read(1 << 20), b""):
                h.update(block)
    else:
        h.update(data_or_path)
    return h.hexdigest()


def _get(url, into):
    """Download to into.part, then rename it, so a cut-off download never looks finished."""
    part = into.with_name(into.name + ".part")
    part.parent.mkdir(parents=True, exist_ok=True)
    request = urllib.request.Request(url, headers={"User-Agent": "msm-ocr-dataset"})
    with urllib.request.urlopen(request, timeout=60) as r, open(part, "wb") as f:
        shutil.copyfileobj(r, f, 1 << 20)
    part.replace(into)


def _check(file, want, url):
    got = _sha256(file)
    if got != want:
        file.unlink()
        raise SystemExit(f"wrong checksum for {url}\n  want {want}\n  got  {got}\nthe file was deleted; run again to retry")


def fetch(items=ALL, root=None, verify=False):
    """Download whatever is missing. Files that are already there are kept (with verify, only if their checksum is right)."""
    root = root or ROOT
    cache = root / ".cache"
    for d in items:
        target = path(d, root)
        want = d.member_sha256 if d.member else d.sha256
        if target.exists() and target.stat().st_size > 0:
            if not verify or _sha256(target) == want:
                continue
            print(f"  {d.dest}: wrong checksum, downloading again", flush=True)
        print(f"downloading {d.dest}", flush=True)
        if not d.member:
            _get(d.url, target)
            _check(target, d.sha256, d.url)
            continue
        archive = cache / Path(d.url).name
        if not archive.exists():
            _get(d.url, archive)
        _check(archive, d.sha256, d.url)
        with tarfile.open(archive) as tar:
            data = tar.extractfile(d.member).read()
        if _sha256(data) != d.member_sha256:
            raise SystemExit(f"wrong checksum for {d.member} in {d.url}")
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    # Archives are only kept until every file in them is out.
    if cache.exists() and all(path(d, root).exists() for d in ALL if d.member):
        shutil.rmtree(cache)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--verify", action="store_true", help="check every file's checksum")
    fetch(verify=ap.parse_args().verify)
    print(f"all {len(ALL)} sources are in {ROOT}")
