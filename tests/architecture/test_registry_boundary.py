from __future__ import annotations

import hashlib
import json
from pathlib import Path
import tomllib
import unittest

ROOT = Path(__file__).resolve().parents[2]
CATALOG = ROOT / "registry" / "catalog-index.json"
LOCK = ROOT / "deps.lock"


class RegistryOwnershipBoundaryTests(unittest.TestCase):
    def test_cdin_product_catalog_is_static_and_digest_pinned(self) -> None:
        self.assertTrue(CATALOG.is_file(), "CDIN must provide its product Catalog input")
        lock = tomllib.loads(LOCK.read_text(encoding="utf-8"))
        pin = lock.get("tooling", {}).get("cdin_catalog", {})
        self.assertEqual(pin.get("path"), "registry/catalog-index.json")
        self.assertRegex(pin.get("sha256", ""), r"^[0-9a-f]{64}$")
        self.assertEqual(
            hashlib.sha256(CATALOG.read_bytes()).hexdigest(),
            pin["sha256"],
            "the CDIN Product Catalog must match its immutable deps.lock digest",
        )

        document = json.loads(CATALOG.read_text(encoding="utf-8"))
        self.assertEqual(document.get("catalog_id"), "cdin-components")
        self.assertIn("entries", document)
        self.assertNotIn("release_sources", document)

    def test_registry_wrapper_uses_the_verified_product_catalog(self) -> None:
        source = (ROOT / "scripts" / "registry.py").read_text(encoding="utf-8")
        self.assertIn('REGISTRY_CATALOG = ROOT / "registry" / "catalog-index.json"', source)
        self.assertIn("catalog = verify_product_catalog()", source)
        self.assertNotIn(
            'REGISTRY_CATALOG = REGISTRY_SOURCE / "catalogs" / "cdin-components" / "catalog-index.json"',
            source,
        )

    def test_product_definitions_do_not_duplicate_catalog_locations(self) -> None:
        product_definitions = sorted((ROOT / "registry").glob("product-definition.*.yaml"))
        self.assertTrue(product_definitions, "expected the CDIN Product Definitions")
        for path in product_definitions:
            content = path.read_text(encoding="utf-8")
            for field in (
                "metadata_uri",
                "metadata_sha256",
                "repository_uri",
                "raw.githubusercontent.com",
            ):
                with self.subTest(path=path.name, field=field):
                    self.assertNotIn(field, content)


if __name__ == "__main__":
    unittest.main()
