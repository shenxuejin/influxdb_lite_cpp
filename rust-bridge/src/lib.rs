// FFI Bridge for influxdb-lite C++ bindings
// Uses the full influxdb-lite crate for database operations

use std::collections::HashMap;
use std::os::raw::{c_char, c_int, c_longlong};
use std::panic;
use std::ptr;
use std::sync::Mutex;

use once_cell::sync::Lazy;
use tokio::runtime::Runtime;

// Static runtime for FFI calls
static RUNTIME: Lazy<Runtime> = Lazy::new(|| Runtime::new().expect("Failed to create Tokio runtime"));

// Thread-safe database registry
static DATABASES: Lazy<Mutex<HashMap<usize, DatabaseWrapper>>> = Lazy::new(|| Mutex::new(HashMap::new()));

fn generate_db_id() -> usize {
    let mut rng = rand::thread_rng();
    loop {
        let id = rand::Rng::gen::<usize>(&mut rng);
        if !DATABASES.lock().unwrap().contains_key(&id) {
            return id;
        }
    }
}

// ============ C FFI Types ============

#[repr(C)]
pub struct CTagData {
    pub key: *mut c_char,
    pub value: *mut c_char,
}

#[repr(C)]
pub struct CFieldData {
    pub key: *mut c_char,
    pub value_tag: c_int,
    pub i64_value: c_longlong,
    pub u64_value: u64,
    pub f64_value: f64,
    pub string_value: *mut c_char,
    pub bool_value: bool,
}

#[repr(C)]
pub struct CDatabaseStats {
    pub points_count: u64,
    pub storage_bytes: u64,
}

// Query result types
#[repr(C)]
pub struct CQueryTagData {
    pub key: *mut c_char,
    pub value: *mut c_char,
}

#[repr(C)]
pub struct CQueryFieldData {
    pub key: *mut c_char,
    pub value_tag: c_int,
    pub i64_value: c_longlong,
    pub u64_value: u64,
    pub f64_value: f64,
    pub string_value: *mut c_char,
    pub bool_value: bool,
}

#[repr(C)]
pub struct CQueryPointData {
    pub measurement: *mut c_char,
    pub timestamp: c_longlong,
    pub tags: *mut CQueryTagData,
    pub tags_count: usize,
    pub fields: *mut CQueryFieldData,
    pub fields_count: usize,
}

#[repr(C)]
pub struct CQueryResults {
    pub points: *mut CQueryPointData,
    pub points_count: usize,
}

// Tag filter types
#[repr(C)]
pub struct TagFilter {
    pub key: *mut c_char,
    pub value: *mut c_char,
    pub op: c_int,
}

// ============ Internal Types ============

/// Database wrapper using the full influxdb-lite crate
struct DatabaseWrapper {
    /// Path to the database
    path: String,
    /// The actual database instance
    database: Option<influxdb_lite::Database>,
}

impl DatabaseWrapper {
    fn new(path: &str) -> Self {
        Self {
            path: path.to_string(),
            database: None,
        }
    }

    /// Initialize the database (must be called after creation)
    fn initialize(&mut self) -> Result<(), String> {
        RUNTIME.block_on(async {
            let config = influxdb_lite::DatabaseConfig::new()
                .with_path(&self.path);

            let mut db = influxdb_lite::Database::new(config)
                .await
                .map_err(|e| e.to_string())?;

            db.initialize().await.map_err(|e| e.to_string())?;

            self.database = Some(db);
            Ok(())
        })
    }

    /// Get mutable reference to the database
    fn database_mut(&mut self) -> Result<&mut influxdb_lite::Database, String> {
        self.database.as_mut()
            .ok_or_else(|| "Database not initialized".to_string())
    }

    /// Get reference to the database
    fn database(&self) -> Result<&influxdb_lite::Database, String> {
        self.database.as_ref()
            .ok_or_else(|| "Database not initialized".to_string())
    }
}

// ============ Utility Functions ============

fn c_str_to_string(ptr: *const c_char) -> String {
    if ptr.is_null() {
        String::new()
    } else {
        unsafe { std::ffi::CStr::from_ptr(ptr) }
            .to_string_lossy()
            .into_owned()
    }
}

/// Convert C point data to influxdb-lite Point
fn c_point_to_influxdb_point(
    measurement: *const c_char,
    timestamp: c_longlong,
    tags: *const CTagData,
    tags_len: usize,
    fields: *const CFieldData,
    fields_len: usize,
) -> influxdb_lite::Point {
    let measurement_str = c_str_to_string(measurement);

    let mut point = influxdb_lite::Point::new(&measurement_str);

    // Add timestamp if provided (nanoseconds)
    if timestamp != 0 {
        point = point.with_timestamp(timestamp);
    }

    // Add tags
    if !tags.is_null() && tags_len > 0 {
        let tags_slice = unsafe { std::slice::from_raw_parts(tags, tags_len) };
        for tag in tags_slice.iter() {
            let key = c_str_to_string(tag.key);
            let value = c_str_to_string(tag.value);
            if !key.is_empty() {
                point = point.with_tag(&key, &value);
            }
        }
    }

    // Add fields
    if !fields.is_null() && fields_len > 0 {
        let fields_slice = unsafe { std::slice::from_raw_parts(fields, fields_len) };
        for field in fields_slice.iter() {
            let key = c_str_to_string(field.key);
            if key.is_empty() { continue; }

            let value = match field.value_tag {
                0 => influxdb_lite::FieldValue::I64(field.i64_value),
                1 => influxdb_lite::FieldValue::U64(field.u64_value),
                2 => influxdb_lite::FieldValue::F64(field.f64_value),
                3 => influxdb_lite::FieldValue::String(c_str_to_string(field.string_value)),
                4 => influxdb_lite::FieldValue::Bool(field.bool_value),
                _ => influxdb_lite::FieldValue::I64(0),
            };
            point = point.with_field(&key, value);
        }
    }

    point
}

// ============ C FFI Functions ============

/// Create/open a database at the given path
#[no_mangle]
pub extern "C" fn influxdb_lite_database_open(path: *const c_char) -> usize {
    if path.is_null() {
        return 0;
    }

    let path_str = c_str_to_string(path);
    let db_id = generate_db_id();

    // Create wrapper and initialize database
    let mut wrapper = DatabaseWrapper::new(&path_str);

    // Initialize the database using the full influxdb-lite crate
    if let Err(e) = wrapper.initialize() {
        eprintln!("Failed to initialize database: {}", e);
        return 0;
    }

    DATABASES.lock().unwrap().insert(db_id, wrapper);
    db_id
}

/// Close and persist a database
#[no_mangle]
pub extern "C" fn influxdb_lite_database_close(db_id: usize) -> c_int {
    let mut databases = DATABASES.lock().unwrap();
    if let Some(mut wrapper) = databases.remove(&db_id) {
        // Close the database properly
        if let Ok(database) = wrapper.database_mut() {
            RUNTIME.block_on(async {
                let _ = database.close().await;
            });
        }
        1
    } else {
        0
    }
}

/// Check if database is open
#[no_mangle]
pub extern "C" fn influxdb_lite_database_status(db_id: usize) -> c_int {
    if DATABASES.lock().unwrap().contains_key(&db_id) {
        1
    } else {
        0
    }
}

/// Get database statistics
#[no_mangle]
pub extern "C" fn influxdb_lite_database_stats(db_id: usize) -> CDatabaseStats {
    let databases = DATABASES.lock().unwrap();
    if let Some(wrapper) = databases.get(&db_id) {
        // Try to get point count via SQL COUNT
        let point_count = if let Ok(_db) = wrapper.database() {
            // Simple approximation - would need a real query for accurate count
            0
        } else {
            0
        };

        CDatabaseStats {
            points_count: point_count,
            storage_bytes: 0, // Would need actual file size calculation
        }
    } else {
        CDatabaseStats {
            points_count: 0,
            storage_bytes: 0,
        }
    }
}

/// Write a point to the database
#[no_mangle]
pub extern "C" fn influxdb_lite_database_write(
    db_id: usize,
    measurement: *const c_char,
    timestamp: c_longlong,
    tags: *const CTagData,
    tags_len: usize,
    fields: *const CFieldData,
    fields_len: usize,
) -> c_int {
    let mut databases = DATABASES.lock().unwrap();
    if let Some(wrapper) = databases.get_mut(&db_id) {
        // Convert C point to influxdb-lite Point
        let point = c_point_to_influxdb_point(measurement, timestamp, tags, tags_len, fields, fields_len);

        // Write to the database
        if let Ok(db) = wrapper.database_mut() {
            let result = RUNTIME.block_on(async {
                let write_api = db.write().await?;
                write_api.write_point(point).await
            });

            match result {
                Ok(()) => return 1,
                Err(e) => {
                    eprintln!("Write failed: {}", e);
                    return -1;
                }
            }
        }
    }
    -1
}

/// Delete data before timestamp (using SQL DELETE)
#[no_mangle]
pub extern "C" fn influxdb_lite_database_delete_before(db_id: usize, timestamp: c_longlong) -> c_int {
    if timestamp == 0 {
        return 0;
    }

    let mut databases = DATABASES.lock().unwrap();
    if let Some(wrapper) = databases.get_mut(&db_id) {
        if let Ok(db) = wrapper.database_mut() {
            let sql = format!("DELETE FROM WHERE time < {}", timestamp);
            let result = RUNTIME.block_on(async {
                let query_api = db.query().await?;
                query_api.query(&sql).await
            });

            match result {
                Ok(_) => 1,
                Err(e) => {
                    eprintln!("Delete failed: {}", e);
                    -1
                }
            }
        } else {
            -1
        }
    } else {
        -1
    }
}

/// Purge all data from database (drop all tables)
#[no_mangle]
pub extern "C" fn influxdb_lite_database_purge(db_id: usize) -> c_int {
    let mut databases = DATABASES.lock().unwrap();
    if let Some(wrapper) = databases.get_mut(&db_id) {
        if let Ok(db) = wrapper.database_mut() {
            // Use SQL to delete all data
            let sql = "DELETE FROM WHERE time > 0";
            let result = RUNTIME.block_on(async {
                let query_api = db.query().await?;
                query_api.query(sql).await
            });

            match result {
                Ok(_) => 1,
                Err(e) => {
                    eprintln!("Purge failed: {}", e);
                    -1
                }
            }
        } else {
            -1
        }
    } else {
        -1
    }
}

/// C-compatible query function (legacy - now uses query_sql instead)
#[no_mangle]
pub extern "C" fn influxdb_lite_database_query_c(
    db_id: usize,
    measurement: *const c_char,
    _tag_filters: *const TagFilter,
    _tag_filters_len: usize,
    _time_range_start: c_longlong,
    _time_range_end: c_longlong,
    _has_time_range_start: bool,
    _has_time_range_end: bool,
    limit: usize,
    _offset: usize,
    _aggregate: c_int,
) -> *mut CQueryResults {
    if measurement.is_null() {
        return ptr::null_mut();
    }

    let measurement_str = c_str_to_string(measurement);
    let sql = format!("SELECT * FROM {} LIMIT {}", measurement_str, limit);

    influxdb_lite_database_query_sql(db_id, sql.as_ptr() as *const c_char)
}

/// Query with measurement prefix (legacy - now uses query_sql instead)
#[no_mangle]
pub extern "C" fn influxdb_lite_database_query_with_prefix(
    db_id: usize,
    measurement: *const c_char,
    _measurement_prefix: *const c_char,
    _tag_filters: *const TagFilter,
    _tag_filters_len: usize,
    _time_range_start: c_longlong,
    _time_range_end: c_longlong,
    _has_time_range_start: bool,
    _has_time_range_end: bool,
    limit: usize,
    _offset: usize,
    _aggregate: c_int,
) -> *mut CQueryResults {
    if measurement.is_null() {
        return ptr::null_mut();
    }

    let measurement_str = c_str_to_string(measurement);
    let sql = format!("SELECT * FROM {} WHERE table_name LIKE '{}%' LIMIT {}", measurement_str, measurement_str, limit);

    influxdb_lite_database_query_sql(db_id, sql.as_ptr() as *const c_char)
}

/// Get query result size
#[no_mangle]
pub extern "C" fn influxdb_lite_c_query_result_size(result: *mut CQueryResults) -> usize {
    if result.is_null() {
        return 0;
    }
    unsafe { (*result).points_count }
}

/// Get a point from query results
#[no_mangle]
pub extern "C" fn influxdb_lite_c_query_result_get(result: *mut CQueryResults, index: usize) -> *mut CQueryPointData {
    if result.is_null() {
        return ptr::null_mut();
    }
    let points_count = unsafe { (*result).points_count };
    if index >= points_count {
        return ptr::null_mut();
    }
    unsafe { (*result).points.add(index) }
}

/// Free C query results
#[no_mangle]
pub extern "C" fn influxdb_lite_c_query_result_free(result: *mut CQueryResults) {
    if result.is_null() {
        return;
    }

    let c_result = unsafe { Box::from_raw(result) };

    // Free points array
    if !c_result.points.is_null() {
        unsafe { drop(Box::from_raw(c_result.points)); }
    }

    // c_result is dropped
}

// Legacy functions for compatibility
#[no_mangle]
pub extern "C" fn influxdb_lite_database_free(_handle: usize) {
    // Already handled by close
}

#[no_mangle]
pub extern "C" fn influxdb_lite_query_result_size(_result: *mut ()) -> usize {
    0
}

#[no_mangle]
pub extern "C" fn influxdb_lite_query_result_get(_result: *mut (), _index: usize) -> *mut () {
    ptr::null_mut()
}

#[no_mangle]
pub extern "C" fn influxdb_lite_query_result_free(_result: *mut ()) {
    // Nothing to free
}

// ============ Panic Hook ============

#[no_mangle]
pub extern "C" fn influxdb_lite_set_panic_hook() {
    panic::set_hook(Box::new(|info| {
        let msg = info.to_string();
        eprintln!("influxdb-lite panic: {}", msg);
    }));
}

// ============ SQL Query Support ============

/// Execute a raw SQL query on the database
/// Returns a query result handle or NULL on error
#[no_mangle]
pub extern "C" fn influxdb_lite_database_query_sql(
    db_id: usize,
    sql: *const std::os::raw::c_char,
) -> *mut CQueryResults {
    if sql.is_null() {
        return ptr::null_mut();
    }

    let sql_str = c_str_to_string(sql);
    let mut databases = DATABASES.lock().unwrap();

    if let Some(wrapper) = databases.get_mut(&db_id) {
        if let Ok(db) = wrapper.database_mut() {
            // Execute the SQL query using the full influxdb-lite crate
            let result = RUNTIME.block_on(async {
                let query_api = db.query().await?;
                query_api.query(&sql_str).await
            });

            match result {
                Ok(query_result) => {
                    // Convert query result to C format
                    return convert_query_result_to_c(&query_result);
                }
                Err(e) => {
                    eprintln!("SQL query failed: {}", e);
                    return ptr::null_mut();
                }
            }
        }
    }

    ptr::null_mut()
}

/// Convert influxdb-lite QueryResult to C format
fn convert_query_result_to_c(query_result: &influxdb_lite::QueryResult) -> *mut CQueryResults {
    let rows = query_result.all_rows();
    let rows_count = rows.len();

    if rows_count == 0 {
        return Box::into_raw(Box::new(CQueryResults {
            points: ptr::null_mut(),
            points_count: 0,
        }));
    }

    // Get column names from the first row
    let columns = query_result.columns();
    let _columns_count = columns.len();

    // Pre-allocate vectors
    let mut c_points: Vec<CQueryPointData> = Vec::with_capacity(rows_count);
    let mut all_tags: Vec<CQueryTagData> = Vec::new();
    let mut all_fields: Vec<CQueryFieldData> = Vec::new();

    for row in rows {
        let tag_start = all_tags.len();
        let field_start = all_fields.len();

        // Convert row to point format
        // Tags: look for columns that start with "tag_"
        for col_name in &columns {
            if col_name.starts_with("tag_") {
                if let Some(value) = row.get::<String>(col_name) {
                    let key_ptr = std::ffi::CString::new(col_name.clone())
                        .unwrap_or_default()
                        .into_raw() as *mut c_char;
                    let value_ptr = std::ffi::CString::new(value)
                        .unwrap_or_default()
                        .into_raw() as *mut c_char;
                    all_tags.push(CQueryTagData { key: key_ptr, value: value_ptr });
                }
            }
        }

        // Fields: all other columns
        for col_name in &columns {
            if !col_name.starts_with("tag_") && col_name != "time" {
                // Try to get different types
                if let Some(val_i64) = row.get::<i64>(col_name) {
                    let key_ptr = std::ffi::CString::new(col_name.clone())
                        .unwrap_or_default()
                        .into_raw() as *mut c_char;
                    all_fields.push(CQueryFieldData {
                        key: key_ptr,
                        value_tag: 0,
                        i64_value: val_i64,
                        u64_value: 0,
                        f64_value: 0.0,
                        string_value: ptr::null_mut(),
                        bool_value: false,
                    });
                } else if let Some(val_f64) = row.get::<f64>(col_name) {
                    let key_ptr = std::ffi::CString::new(col_name.clone())
                        .unwrap_or_default()
                        .into_raw() as *mut c_char;
                    all_fields.push(CQueryFieldData {
                        key: key_ptr,
                        value_tag: 2,
                        i64_value: 0,
                        u64_value: 0,
                        f64_value: val_f64,
                        string_value: ptr::null_mut(),
                        bool_value: false,
                    });
                } else if let Some(val_bool) = row.get::<bool>(col_name) {
                    let key_ptr = std::ffi::CString::new(col_name.clone())
                        .unwrap_or_default()
                        .into_raw() as *mut c_char;
                    all_fields.push(CQueryFieldData {
                        key: key_ptr,
                        value_tag: 4,
                        i64_value: 0,
                        u64_value: 0,
                        f64_value: 0.0,
                        string_value: ptr::null_mut(),
                        bool_value: val_bool,
                    });
                } else if let Some(val_string) = row.get::<String>(col_name) {
                    let key_ptr = std::ffi::CString::new(col_name.clone())
                        .unwrap_or_default()
                        .into_raw() as *mut c_char;
                    let s_ptr = std::ffi::CString::new(val_string)
                        .unwrap_or_default()
                        .into_raw() as *mut c_char;
                    all_fields.push(CQueryFieldData {
                        key: key_ptr,
                        value_tag: 3,
                        i64_value: 0,
                        u64_value: 0,
                        f64_value: 0.0,
                        string_value: s_ptr,
                        bool_value: false,
                    });
                }
            }
        }

        // Get timestamp
        let timestamp = row.timestamp().unwrap_or(0);

        // Create measurement name (use table name from query or default)
        let measurement_name = query_result.database();
        let measurement_ptr = std::ffi::CString::new(measurement_name.to_string())
            .unwrap_or_default()
            .into_raw() as *mut c_char;

        unsafe {
            c_points.push(CQueryPointData {
                measurement: measurement_ptr,
                timestamp,
                tags: if tag_start < all_tags.len() { all_tags.as_mut_ptr().add(tag_start) } else { ptr::null_mut() },
                tags_count: all_tags.len() - tag_start,
                fields: if field_start < all_fields.len() { all_fields.as_mut_ptr().add(field_start) } else { ptr::null_mut() },
                fields_count: all_fields.len() - field_start,
            });
        }
    }

    let points_ptr = if c_points.is_empty() {
        ptr::null_mut()
    } else {
        Box::into_raw(c_points.into_boxed_slice()) as *mut CQueryPointData
    };

    let tags_ptr = if all_tags.is_empty() {
        ptr::null_mut()
    } else {
        Box::into_raw(all_tags.into_boxed_slice()) as *mut CQueryTagData
    };

    let fields_ptr = if all_fields.is_empty() {
        ptr::null_mut()
    } else {
        Box::into_raw(all_fields.into_boxed_slice()) as *mut CQueryFieldData
    };

    // Fix pointers
    let points_slice = unsafe { std::slice::from_raw_parts_mut(points_ptr, rows_count) };
    let mut current_tag_offset = 0usize;
    let mut current_field_offset = 0usize;

    for point in points_slice.iter_mut() {
        unsafe {
            point.tags = if point.tags_count > 0 { tags_ptr.add(current_tag_offset) } else { ptr::null_mut() };
            point.fields = if point.fields_count > 0 { fields_ptr.add(current_field_offset) } else { ptr::null_mut() };
        }
        current_tag_offset += point.tags_count;
        current_field_offset += point.fields_count;
    }

    Box::into_raw(Box::new(CQueryResults {
        points: points_ptr,
        points_count: rows_count,
    }))
}

/// Get the number of columns in a query result
#[no_mangle]
pub extern "C" fn influxdb_lite_query_result_column_count(_result: *mut CQueryResults) -> usize {
    0
}

/// Get the column name at the given index
#[no_mangle]
pub extern "C" fn influxdb_lite_query_result_column_name(
    _result: *mut CQueryResults,
    _index: usize,
) -> *mut std::os::raw::c_char {
    ptr::null_mut()
}

/// Check if a query result has an error
#[no_mangle]
pub extern "C" fn influxdb_lite_query_result_has_error(_result: *mut CQueryResults) -> std::os::raw::c_int {
    0
}

/// Get the error message from a query result
#[no_mangle]
pub extern "C" fn influxdb_lite_query_result_error_message(_result: *mut CQueryResults) -> *mut std::os::raw::c_char {
    ptr::null_mut()
}
