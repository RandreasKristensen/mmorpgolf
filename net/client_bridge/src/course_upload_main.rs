//! Owner SDK ingestion and optional byte-exact scoped-transfer verification.
//! Inputs are compiler-generated upload.tsv plus immutable .course files.
mod module_bindings;
use module_bindings::*;
use spacetimedb_sdk::{DbContext, Table, SubscriptionHandle as _};
use spacetimedb_sdk::__codegen::InternalError;
use std::{error::Error, fs::{self, File}, io::{Read, Seek, SeekFrom}, path::Path,
    sync::mpsc::{channel, Sender}, time::{Duration, Instant}, thread};
type Result<T> = std::result::Result<T, Box<dyn Error>>;
type Done = Box<dyn FnOnce(&ReducerEventContext, std::result::Result<std::result::Result<(), String>, InternalError>) + Send>;
const CHUNK: usize = 65536;
fn call(invoke: impl FnOnce(Done) -> spacetimedb_sdk::Result<()>) -> Result<()> {
    let (send, receive) = channel();
    invoke(Box::new(move |_, result| {
        let result = result.map_err(|error| error.to_string()).and_then(|value| value);
        let _ = send.send(result);
    }))?;
    receive.recv_timeout(Duration::from_secs(60))??;
    Ok(())
}
fn wait_for(mut ready: impl FnMut() -> bool) -> Result<()> {
    let until = Instant::now() + Duration::from_secs(60);
    while !ready() {
        if Instant::now() >= until { return Err("subscription update timed out".into()); }
        thread::sleep(Duration::from_millis(5));
    }
    Ok(())
}
fn signal(send: &Sender<std::result::Result<(), String>>, result: std::result::Result<(), String>) {
    let _ = send.send(result);
}
fn digest(value: &str) -> bool {
    value.len() == 64 && value.bytes().all(|byte| byte.is_ascii_digit() || (b'a'..=b'f').contains(&byte))
}
fn verify_transfer(conn: &DbConnection, revision: &str, size: usize, file: &mut File) -> Result<()> {
    let (send, receive) = channel();
    let errors = send.clone();
    let subscription = conn.subscription_builder()
        .on_applied(move |_| signal(&send, Ok(())))
        .on_error(move |_, error| signal(&errors, Err(error.to_string())))
        .subscribe(["SELECT * FROM my_course_chunks"]);
    receive.recv_timeout(Duration::from_secs(60))??;
    let chunks = size.div_ceil(CHUNK);
    for first in (0..chunks).step_by(16) {
        let count = (chunks - first).min(16);
        call(|done| conn.reducers.request_course_transfer_then(revision.to_owned(), first as u32, count as u32, done))?;
        wait_for(|| {
            let rows: Vec<_> = conn.db.my_course_chunks().iter().collect();
            rows.len() == count && rows.iter().all(|row| row.revision == revision && row.section == 0 &&
                row.index >= first as u32 && row.index < (first + count) as u32)
        })?;
        for row in conn.db.my_course_chunks().iter() {
            let offset = row.index as usize * CHUNK;
            let mut expected = vec![0; (size - offset).min(CHUNK)];
            file.seek(SeekFrom::Start(offset as u64))?;
            file.read_exact(&mut expected)?;
            if expected != row.data { return Err("scoped transfer changed package bytes".into()); }
        }
    }
    call(|done| conn.reducers.clear_course_transfer_then(done))?;
    subscription.unsubscribe()?;
    Ok(())
}
fn main() -> Result<()> {
    let args: Vec<_> = std::env::args().skip(1).collect();
    if args.len() < 4 { return Err("usage: mmorpgolf-course-upload SERVER DATABASE PACKAGE_DIR TOKEN_FILE [--verify-transfer] [--upload-only] [--seal-only] [--activate-only] [--chunk-limit N] [--course ID] [--expected SHA] [--expected-pending SHA] [--cleanup] [--maintenance-start|--maintenance-step|--maintenance-finish]".into()); }
    let option = |key: &str| args.iter().position(|arg| arg == key).and_then(|index| args.get(index + 1));
    let has = |key: &str| args.iter().any(|arg| arg == key);
    let limit: usize = option("--chunk-limit").map(|value| value.parse()).transpose()?.unwrap_or(usize::MAX);
    let token = if args[3] == "-" { None } else { Some(fs::read_to_string(&args[3])?.trim().to_owned()) };
    let (send, receive) = channel();
    let errors = send.clone();
    let conn = DbConnection::builder().with_uri(&args[0]).with_database_name(&args[1])
        .with_token(token)
        .on_connect(move |_, _, _| signal(&send, Ok(())))
        .on_connect_error(move |_, error, _| signal(&errors, Err(error.to_string())))
        .build()?;
    let runner = conn.run_threaded();
    receive.recv_timeout(Duration::from_secs(60))??;
    let (send, receive) = channel();
    let errors = send.clone();
    let status = conn.subscription_builder()
        .on_applied(move |_| signal(&send, Ok(())))
        .on_error(move |_, error| signal(&errors, Err(error.to_string())))
        .subscribe(["SELECT * FROM my_course_upload", "SELECT * FROM my_course_deployment", "SELECT * FROM course_catalog_entries"]);
    receive.recv_timeout(Duration::from_secs(60))??;
    let directory = Path::new(&args[2]);
    for line in fs::read_to_string(directory.join("upload.tsv"))?.lines() {
        let fields: Vec<_> = line.split('\t').collect();
        if fields.len() != 5 || !digest(fields[1]) || !digest(fields[2]) { return Err("invalid upload index".into()); }
        let (id, revision, dependency) = (fields[0], fields[1], fields[2]);
        if option("--course").is_some_and(|selected| selected != id) { continue; }
        let size: usize = fields[3].parse()?;
        let hashes: Vec<_> = fields[4].split(',').collect();
        if size == 0 || size > 512 * 1024 * 1024 || hashes.len() != size.div_ceil(CHUNK) || !hashes.iter().all(|hash| digest(hash)) {
            return Err("invalid chunk index".into());
        }
        let mut file = File::open(directory.join(format!("{revision}.course")))?;
        if file.metadata()?.len() != size as u64 { return Err("package length differs from index".into()); }
        let existing = conn.db.course_catalog_entries().iter().find(|row| row.course_id == id);
        let expected = option("--expected").cloned().unwrap_or_else(|| existing.as_ref().map(|row| row.revision.clone()).unwrap_or_default());
        if existing.as_ref().is_some_and(|row| row.revision == revision) && !has("--upload-only") && !has("--activate-only") && !has("--cleanup") && !has("--maintenance-start") && !has("--maintenance-step") && !has("--maintenance-finish") {
            if has("--verify-transfer") { verify_transfer(&conn, revision, size, &mut file)?; }
            println!("{id}: unchanged"); continue;
        }
        call(|done| conn.reducers.begin_course_upload_then(id.to_owned(), revision.to_owned(), dependency.to_owned(), size as u32, done))?;
        wait_for(|| conn.db.my_course_upload().iter().any(|row| row.revision == revision))?;
        if has("--cleanup") {
            for _ in 0..10000 {
                if !conn.db.my_course_upload().iter().any(|row| row.revision == revision) { break; }
                call(|done| conn.reducers.cleanup_course_upload_then(revision.to_owned(), done))?;
            }
            wait_for(|| !conn.db.my_course_upload().iter().any(|row| row.revision == revision))?;
            println!("{id}: staging removed"); continue;
        }
        if has("--maintenance-start") || has("--maintenance-finish") {
            call(|done| conn.reducers.set_course_maintenance_then(id.to_owned(), has("--maintenance-start"), done))?;
            println!("{id}: maintenance {}", if has("--maintenance-start") { "closed" } else { "opened" }); continue;
        }
        if has("--maintenance-step") {
            call(|done| conn.reducers.maintain_course_step_then(id.to_owned(), done))?;
            println!("{id}: bounded maintenance step applied"); continue;
        }
        if !has("--seal-only") && !has("--activate-only") {
            for (index, hash) in hashes.iter().enumerate().take(limit) {
                let mut data = vec![0; (size - index * CHUNK).min(CHUNK)];
                file.seek(SeekFrom::Start((index * CHUNK) as u64))?;
                file.read_exact(&mut data)?;
                call(|done| conn.reducers.upload_course_chunk_then(revision.to_owned(), index as u32, data, (*hash).to_owned(), done))?;
            }
        }
        if has("--upload-only") || limit < hashes.len() { println!("{id}: staged"); continue; }
        if !has("--activate-only") {
            for _ in 0..10000 {
                if conn.db.my_course_upload().iter().any(|row| row.revision == revision && row.phase == 3) { break; }
                call(|done| conn.reducers.seal_course_step_then(revision.to_owned(), done))?;
            }
            if !conn.db.my_course_upload().iter().any(|row| row.revision == revision && row.phase == 3) {
                return Err("seal did not complete".into());
            }
        }
        if !has("--seal-only") {
            let pending = option("--expected-pending").cloned().unwrap_or_else(|| conn.db.my_course_deployment().iter()
                .find(|row| row.course_id == id).map(|row| row.pending_revision).unwrap_or_default());
            call(|done| conn.reducers.activate_course_revision_then(id.to_owned(), revision.to_owned(), expected, pending, done))?;
            wait_for(|| conn.db.course_catalog_entries().iter().any(|row| row.course_id == id && row.revision == revision) ||
                conn.db.my_course_deployment().iter().any(|row| row.course_id == id && row.pending_revision == revision))?;
            let active = conn.db.course_catalog_entries().iter().any(|row| row.course_id == id && row.revision == revision);
            if has("--verify-transfer") && active { verify_transfer(&conn, revision, size, &mut file)?; }
            println!("{id}: {}", if active { "activated" } else { "pending drain" });
        } else { println!("{id}: sealed"); }
    }
    status.unsubscribe()?;
    conn.disconnect()?;
    let _ = runner.join();
    Ok(())
}
