{
  description = "GPU SDF metaball blobs Qt6 QML plugin for Matushell";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = {
    self,
    nixpkgs,
  }: let
    systems = [
      "x86_64-linux"
      "aarch64-linux"
    ];
    forEachSystem = nixpkgs.lib.genAttrs systems;
  in {
    packages = forEachSystem (system: let
      pkgs = nixpkgs.legacyPackages.${system};
      pkg = pkgs.stdenv.mkDerivation {
        pname = "matus-blobs";
        version = "0.1.0";
        src = self;

        nativeBuildInputs = [
          pkgs.cmake
          pkgs.ninja
        ];

        buildInputs = [
          pkgs.qt6.qtbase
          pkgs.qt6.qtdeclarative
          pkgs.qt6.qtshadertools
        ];

        cmakeFlags = [
          "-DCMAKE_INSTALL_LIBDIR=lib"
          "-DINSTALL_QMLDIR=${pkgs.qt6.qtbase.qtQmlPrefix}"
        ];

        meta = {
          description = "GPU SDF metaball blobs Qt6 QML plugin for Matushell";
          homepage = "https://github.com/shreudi/matus-blobs";
          license = pkgs.lib.licenses.gpl3Plus;
          platforms = systems;
        };
      };
    in {
      default = pkg;
      matus-blobs = pkg;
    });
  };
}
