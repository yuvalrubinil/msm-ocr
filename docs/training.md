# Training a new model

Steps 1 to 5 run in `src/vision_pipeline/cnn`, the rest in the repo root. Replace `cnn16-v8` with the new model's name.

**1. Make the dataset**

```sh
uv run python dataset/generate_dataset.py --count 20000 --clean --preview
```

About 80 minutes. It goes to `assets/dataset/synthetic/`, and `--clean` replaces the dataset there: move that folder aside first to keep it. The sources are downloaded the first time only. Check a few pages in `synthetic/preview/`.

**2. Train**

```sh
uv run python training/train.py --name cnn16-v8 --images 60000 --rounds 60
```

About 16 minutes. The best round is kept in `assets/models/cnn16-v8/best.pt`.

**3. Score it on the test split**

```sh
uv run python training/evaluate.py ../../../assets/models/cnn16-v8/best.pt
```

**4. Compare it with the models before it**

```sh
uv run python training/compare.py cnn16-v4 cnn16-v7 cnn16-v8
```

Any names in `assets/models/`, the first being the one to beat. It prints two tables: the test split, by class and by source, and the benchmark's real photos, by type of exercise, with how many exercises got worse than the first model. It exports each model to `assets/models/<name>/ncnn` the first time, and builds the C++ for a model with other classes (such as `cnn16-v4`) in `build/classes-<n>`. About 5 minutes.

**5. See where it falls short**

```sh
uv run python training/shortfall.py cnn16-v8 cnn16-v4
```

Every benchmark exercise the first model reads worse than the second, as pictures in `assets/models/cnn16-v8/shortfall-vs-cnn16-v4-1.png`: each symbol with what both models read it as. Stop here if you don't want this model.

**6. Make it the model**

```sh
cp assets/models/cnn16-v8/ncnn/symbols.* assets/model/
python3 src/vision_pipeline/tools/benchmark.py
```

The benchmark now compares it with the last release.

If the classes changed, update `kClasses` and `kClassCount` in `src/vision_pipeline/cnn/net.h`, and build again.

**7. Accept the benchmark**

```sh
python3 src/vision_pipeline/tools/benchmark.py --save
```

**8. Put it in the Android library**

```sh
npm run android
```

To try it on a phone too:

```sh
cd src/sdk/android && ./gradlew :example:installRelease
```

**9. Write it down**

Put the accuracy from step 3 in [cnn](cnn.md), and what changed in `CHANGELOG.md`.

More: [the dataset](dataset.md), [cnn](cnn.md), [the benchmark](benchmark.md).
