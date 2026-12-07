"""Read-only frozen-source audit with independently reproduced managed app ports."""
from pathlib import Path
import hashlib,json,tarfile,zipfile
from port_fence_readers import verify_and_apply

ROOT=Path(__file__).resolve().parents[1]
verify_and_apply(False)
profile=json.loads((ROOT/'adapter/fence_read_profile.json').read_text())
managed={e['file']:e['sha256'] for e in profile['private_app_files']}
managed.update({
    'generated/default/timeshift_funcs.h': '101f678d8726200914bb4323f1fed60afe43bb79a378d9f9bf824081b18b0406',
    'generated/default/timeshift_init.cpp': '63abd75b5b571ab91103ac2c7494fbc416d15ca90c4cc4a2456898124ebe4581',
    'generated/default/timeshift_register.cpp': '6d2fa8961ffabdc248a43ae52074c3763c1f6f104f7a98c01f8eaa5367bcfd9c',
    'generated/default/timeshift_pch.h': '782d66f7f9b09ac22787c2ec1c28788ad0042ff6f02fa48584a690e99a7450c9',
})

sdk_managed = {
    'src/kernel/xboxkrnl/xboxkrnl_io.cpp': '6ece7776197cefbd636ef65911ad799d90624df250c2628a90538fd4189d981a',
    'src/audio/CMakeLists.txt': '212583c6d54ccc186fd45e4fddd3bebaa1a74651c9946b103ee59c75b801e076',
    'src/audio/audio_system.cpp': '6ea8bfeb9940ff9a88f66f84f680ab6d7b037a86687d38ec0bec2c69434abcd6',
    'src/audio/nop/nop_audio_system.cpp': '28f8219d17f66433ef9928ed8ba6eada83389506e937a0e6e9c9f60ecdc3c080',
    'src/core/threading_posix.cpp': '9738f5e956d46cdc4715b883f9e02a972587ec42381a888ed2130722d09bf2f6',
    'src/core/filesystem_posix.cpp': '9b15cbedbd26e527e90fc0f6d9331da2088af941b7e450674bae9040f27e886e',
    'src/filesystem/devices/host_path_file.cpp': '8b2c00fdc542cbcd1675ffccb4a6362ac7810c916622557946aaf432a2a233fd',
    'include/rex/filesystem.h': '5cf9c73d8467ed9546d3e86621b101e9c0144eb8a3a7f93ad6cdff09fb3e38ea',
    'include/rex/filesystem/file.h': 'b2f7b2735318c679f3b749162e7914f12460c159203f9a378ccfa20b82fc1e6e',
    'include/rex/filesystem/devices/host_path_file.h': '89035ba1396a400ed1caebc5b19738ebc9f44a3d56932b0b8906eb3b576e73e9',
    'src/audio/xma_context.cpp': '19691aa0a2ac6b426b62aacc81b334c8555cd9de27fec7520bde597eceb8b1bc',
    'src/audio/xma_decoder.cpp': '03517a16134b63672c6ee6982dc0e2d8bab75fcae61e7dd88df02b3afc264c9b',
    'src/audio/xma_decoder_switch.cpp': 'a5c95bdef00681ccbdd5bd273015446dd95c71ec664424ed525b80ee2bc15e85',
    'src/graphics/switch_native/native_textures.cpp': '8b6820aeecdd769851d930ca467986ffbed36795352403d97ed52782a810baac',
    'include/rex/audio/xma/context.h': '3cbe892635b066fafcaaceae7e9e7d10675f1a2416d3f97a2fd74dbaca7a7fed',
    'include/rex/system/xmemory.h': 'bce2cc8df17db59400d8906792c578b2b5d20f74cc59c7b47f962fe89fad58ba',
    'src/ui/switch/rex_app_switch.cpp': '2a30b6f41ce1af03564b618801126b22bee6756b63c22a410c38b28995910014',
    'src/input/switch/switch_input_driver.cpp': 'e9f2966e4d7282b7f6798d3bcf295249f61fe098920b47b3979ed7b573c0d657',
    'src/input/switch/switch_input_driver.h': '5279b0c39440cbfef6b5c62f4919cc412d764b06636a5adf3aba931fbae68d1a',
    'src/core/guest_memory_switch.cpp': 'd43c4201a6ed251c227671f5c74e4362ac348c0228c3251b4d7dc1ca6416425e',
    'src/system/xmemory.cpp': '634e3e9045f3af8fa18c4bda09ab92cec7fd63f309ca65db586328c6c3853e07',
    'src/system/xthread.cpp': 'a35510f7185dd1cd0263639a1cca837838b464a2d976f295e811c9c0a53dee43',
    'src/kernel/xboxkrnl/xboxkrnl_threading.cpp': 'a88c76e6ad44d6cc32447d74861e3eba3a69105cd664f36f0ec0c478cdb6d054',
    'src/ui/switch/windowed_app_main_switch.cpp': '3d086d1852a8da575681d4baf12112ddcdfbeddbf84ab524d20a7d08fbbd8b44',
    'src/kernel/xam/xam_ui_switch.cpp': '6dfde00d8312a5ad71a8ab523b3e2db3495b8efc146bd269d06838bc354778c8',
    'src/system/kernel_state.cpp': '243aaa5cc178b4f6fdc10be16af5515262686cf60e758c8a94cdf9ce2d782281',
    'src/system/xam/content_manager.cpp': '618f23f4866b33c3fb32ddb4cee672da90698a75ffa38ae8a192b51fb15bef9f',
    'include/rex/system/xam/user_profile.h': '0c7bd5abd50dcecc7afe07375e75263283cd7297543f2c5c099a7fff948a29e2',
    'src/system/xam/user_profile.cpp': 'cef84db35be75a9a931743231c3b6e8cb40c538a408c08911312fbcf6900dc02',
    'src/system/achievement_manager.cpp': '780f0b241f56778dc9f80df6d3cd40612366996c4d874c20781e46840a9fd018',
    'src/kernel/xam/xam_user.cpp': '3208949935e54ad83472a6125825ed4857d8180e45e3c2582e36f6dd8ea2dd88',
}

frozen=ROOT.parent/'timeshift-recomp/frozen/vulkan-part181'
sdk=frozen/'sdk-source.tar.gz'
assert hashlib.sha256(sdk.read_bytes()).hexdigest()=='b39f2c383853c4832683f11c951117b22bcb5c066b5b720b799da2081c69e342'
sdk_count=0
with tarfile.open(sdk) as source:
 for member in source:
  if member.isdir():continue
  assert member.isfile()
  actual = (ROOT/'private/sdk'/member.name).read_bytes()
  if member.name in sdk_managed:
   assert hashlib.sha256(actual).hexdigest() == sdk_managed[member.name], member.name
  else:
   assert actual == source.extractfile(member).read(), member.name
  sdk_count+=1
app=frozen/'actual-app-source.zip'
assert hashlib.sha256(app.read_bytes()).hexdigest()=='0ad150023558aed5e9601268cd22f49e7c706db1a74b171cf401ebf0fc9a43f2'
app_count=0
with zipfile.ZipFile(app) as source:
 for member in source.infolist():
  if member.is_dir():continue
  actual=(ROOT/'private/app'/member.filename).read_bytes()
  if member.filename in managed:assert hashlib.sha256(actual).hexdigest()==managed[member.filename],member.filename
  else:assert actual==source.read(member),member.filename
  app_count+=1
assert hashlib.sha256((ROOT/'private/dump360/default.xex').read_bytes()).hexdigest()=='0eb9b13de4b44b14f89907b91973209112bca8f229cf7b55e26cc5daa0841050'
(ROOT/'analysis/private-tree-audit.json').write_text(json.dumps(dict(success=True,sdk_unchanged_files=sdk_count-len(sdk_managed),
 managed_sdk_files=len(sdk_managed),
 app_unchanged_files=app_count-len(managed),managed_app_files=len(managed),owned_xex=True),indent=2)+'\n')
print('PASS:',sdk_count-len(sdk_managed),'unchanged SDK files;',len(sdk_managed),'reproduced managed SDK files;',app_count-len(managed),'unchanged app files;',len(managed),'reproduced managed app files; owned XEX identity')
