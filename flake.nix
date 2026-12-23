{
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let pkgs = nixpkgs.legacyPackages.x86_64-linux; in {
      packages.x86_64-linux.default = pkgs.stdenv.mkDerivation {
        name = "swallow";
        src = self;
        buildInputs = [ pkgs.libx11 ];
        installPhase = ''
          install -Dm755 -t $out/bin swallow
          install -Dm644 -t $out/share/swallow shell-integration.sh
        '';
      };
    };
}
