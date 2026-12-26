# Publishing WarpU test candidates

Start with the latest release branch containing .github/workflows/release.yml. The fork's master branch tracks the old project and does not contain this pipeline.

1. Prepare the version in src/wiiu/wiiu.h, launcher metadata, SD instructions, docs/autolab.md and tools/verify_wuhb.py. Add docs/releases/warpu-rcX.Y.Z.md. Review the committed tree for secrets, captures and profiles.
2. Push a single lightweight tag warpu-rcX.Y.Z at the reviewed commit, or create the branch publish/warpu-rcX.Y.Z from that commit with the GitHub integration. If a branch creation does not produce a push event, make the final release notes commit on that branch. Use only one trigger.
3. Check Actions → WarpU release. The build job has read access. Only the publish job receives a short-lived contents write token. It downloads the draft files and checks them byte for byte before publishing a prerelease. It never replaces an existing release. If a draft remains, inspect it before retrying.
4. Verify the public tag, downloads and SHA256SUMS.txt. The new branch or tag does not change the default branch.

Keep Actions enabled on this fork. No personal token or CLI session is stored in the repository. A contributor still needs permission to push the reviewed changes and trigger the release. Never run untrusted code in the publishing job.
